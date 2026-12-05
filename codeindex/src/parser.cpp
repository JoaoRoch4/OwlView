// SPDX-License-Identifier: BSD-3-Clause

#include "parser.h"

#include <clang/AST/ASTConsumer.h>
#include <clang/AST/ASTContext.h>
#include <clang/AST/ASTLambda.h>
#include <clang/AST/Decl.h>
#include <clang/AST/DeclCXX.h>
#include <clang/AST/DeclTemplate.h>
#include <clang/AST/Expr.h>
#include <clang/AST/RawCommentList.h>
#include <clang/AST/RecursiveASTVisitor.h>
#include <clang/Basic/Diagnostic.h>
#include <clang/Basic/FileManager.h>
#include <clang/Basic/SourceManager.h>
#include <clang/Frontend/CompilerInstance.h>
#include <clang/Frontend/FrontendAction.h>
#include <clang/Index/USRGeneration.h>
#include <clang/Tooling/Tooling.h>
#include <llvm/ADT/IntrusiveRefCntPtr.h>
#include <llvm/ADT/SmallString.h>
#include <llvm/Support/VirtualFileSystem.h>

#include <cctype>
#include <chrono>
#include <exception>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "signature.h"

// LLVM 22 is built without exceptions: none may leave a function Clang calls
// (each callback below catches everything and keeps it as a batch error).

namespace codeindex {
namespace {

namespace fs = std::filesystem;
using clang::dyn_cast;
using clang::isa;
using Emit = std::function<bool(const std::string&)>;

/**
 * Which files are the repository's `src/`, each decided once: the path
 * relative to the root, or empty for any other file.
 */
class Files {
 public:
  Files(const fs::path& root, const clang::SourceManager& sources)
      : sources_(sources) {
    std::error_code error;
    root_ = fs::weakly_canonical(root, error);
    if (error) {
      root_ = root.lexically_normal();
    }
  }

  const std::string& relative(clang::FileEntryRef file) {
    const auto* key = &file.getFileEntry();
    if (const auto found = cache_.find(key); found != cache_.end()) {
      return found->second;
    }
    std::error_code error;
    auto path = fs::weakly_canonical(fs::path(file.getName().str()), error);
    if (error) {
      path = fs::path(file.getName().str()).lexically_normal();
    }
    auto name = path.lexically_relative(root_).generic_string();
    if (!name.starts_with("src/")) {
      name.clear();
    }
    return cache_.emplace(key, std::move(name)).first->second;
  }

  /** The file a location is written in, after its macro expansions. */
  const std::string& relativeOf(clang::SourceLocation location) {
    if (location.isInvalid()) {
      return none_;
    }
    const auto file = sources_.getFileEntryRefForID(
        sources_.getFileID(sources_.getExpansionLoc(location)));
    return file ? relative(*file) : none_;
  }

  int lineOf(clang::SourceLocation location) const {
    return static_cast<int>(sources_.getExpansionLineNumber(location));
  }

 private:
  const clang::SourceManager& sources_;
  fs::path root_;
  std::unordered_map<const clang::FileEntry*, std::string> cache_;
  const std::string none_;
};

std::string usrOf(const clang::Decl* decl) {
  llvm::SmallString<128> usr;
  if (decl == nullptr || clang::index::generateUSRForDecl(decl, usr)) {
    return {};
  }
  return std::string(usr);
}

bool implicitInstance(clang::TemplateSpecializationKind kind) {
  return kind == clang::TSK_ImplicitInstantiation;
}

/** The kind of a declaration that is a symbol, or empty when it is not. */
std::string_view kindOf(const clang::Decl* decl) {
  if (decl == nullptr || decl->isImplicit() ||
      decl->getParentFunctionOrMethod() != nullptr) {
    return {};  // Parameters, locals and what a function declares inside.
  }
  if (const auto* ns = dyn_cast<clang::NamespaceDecl>(decl)) {
    return ns->isAnonymousNamespace() ? "" : "namespace";
  }
  if (const auto* record = dyn_cast<clang::CXXRecordDecl>(decl)) {
    if (record->isLambda() || record->getIdentifier() == nullptr) {
      return {};
    }
    if (const auto* spec =
            dyn_cast<clang::ClassTemplateSpecializationDecl>(record);
        spec != nullptr && implicitInstance(spec->getSpecializationKind())) {
      return {};
    }
    if (record->isUnion()) {
      return "union";
    }
    return record->isStruct() ? "struct" : "class";
  }
  if (const auto* enumDecl = dyn_cast<clang::EnumDecl>(decl)) {
    return enumDecl->getIdentifier() != nullptr ? "enum" : "";
  }
  if (isa<clang::EnumConstantDecl>(decl)) {
    return "enumerator";
  }
  if (const auto* fn = dyn_cast<clang::FunctionDecl>(decl)) {
    if (isa<clang::CXXDeductionGuideDecl>(fn) ||
        fn->getFriendObjectKind() != clang::Decl::FOK_None ||
        clang::isLambdaCallOperator(fn) ||
        implicitInstance(fn->getTemplateSpecializationKind())) {
      return {};
    }
    if (isa<clang::CXXConstructorDecl>(fn)) {
      return "constructor";
    }
    if (isa<clang::CXXDestructorDecl>(fn)) {
      return "destructor";
    }
    return isa<clang::CXXMethodDecl>(fn) ? "method" : "function";
  }
  if (const auto* field = dyn_cast<clang::FieldDecl>(decl)) {
    return field->getIdentifier() != nullptr ? "field" : "";
  }
  if (const auto* var = dyn_cast<clang::VarDecl>(decl)) {
    if (isa<clang::ParmVarDecl>(var) || var->isLocalVarDeclOrParm() ||
        implicitInstance(var->getTemplateSpecializationKind())) {
      return {};
    }
    if (var->isStaticDataMember()) {
      return "field";
    }
    return var->isFileVarDecl() ? "variable" : "";
  }
  if (const auto* alias = dyn_cast<clang::TypedefNameDecl>(decl)) {
    return alias->getIdentifier() != nullptr ? "alias" : "";
  }
  return {};
}

/**
 * Where a symbol's row lives: a class or an enum at its definition (the
 * first declaration may be a forward one in another header), null when this
 * unit only declares it; anything else at its first declaration.
 */
const clang::NamedDecl* homeOf(const clang::Decl* decl) {
  if (const auto* tag = dyn_cast<clang::TagDecl>(decl)) {
    return tag->getDefinition();
  }
  return dyn_cast<clang::NamedDecl>(decl->getCanonicalDecl());
}

std::string accessOf(const clang::Decl& decl) {
  switch (decl.getAccess()) {
    case clang::AS_public:
      return "public";
    case clang::AS_protected:
      return "protected";
    case clang::AS_private:
      return "private";
    case clang::AS_none:
      break;
  }
  return {};
}

/** What one parse collects, shared by the action, the consumer and the
 * diagnostics. */
struct Run {
  const Unit& unit;
  fs::path root;
  const Emit& emit;
  Batch& batch;
  std::unique_ptr<Files> files;
};

class Collector : public clang::RecursiveASTVisitor<Collector> {
 public:
  Collector(clang::ASTContext& context, Run& run)
      : context_(context),
        run_(run),
        files_(*run.files),
        policy_(context.getPrintingPolicy()) {
    policy_.SuppressScope = false;
  }

  bool TraverseDecl(clang::Decl* decl) {
    if (decl == nullptr) {
      return true;
    }
    // Nothing declared in another file can hold src/'s symbols, except the
    // scopes src/ reopens.
    if (!isa<clang::TranslationUnitDecl, clang::NamespaceDecl,
             clang::LinkageSpecDecl>(decl) &&
        files_.relativeOf(decl->getLocation()).empty()) {
      return true;
    }
    const bool caller =
        isa<clang::FunctionDecl, clang::VarDecl, clang::FieldDecl>(decl) &&
        !kindOf(decl).empty();
    if (caller) {
      callers_.push_back(decl);
    }
    const bool result = RecursiveASTVisitor::TraverseDecl(decl);
    if (caller) {
      callers_.pop_back();
    }
    return result;
  }

  bool VisitNamedDecl(clang::NamedDecl* decl) {
    const auto kind = kindOf(decl);
    if (kind.empty() || decl->getLocation().isMacroID()) {
      return true;  // Q_OBJECT's members among them.
    }
    if (const auto* ns = dyn_cast<clang::NamespaceDecl>(decl)) {
      noteNamespace(*ns);
      return true;
    }
    const auto* home = homeOf(decl);
    if (home == nullptr || home->getLocation().isMacroID()) {
      return true;
    }
    const auto usr = usrOf(home);
    if (usr.empty()) {
      return true;
    }
    addSymbol(*home, kind, usr);
    addDefinition(*decl, *home, usr);
    return true;
  }

  bool VisitCallExpr(clang::CallExpr* call) {
    if (callers_.empty()) {
      return true;
    }
    const clang::FunctionDecl* callee = call->getDirectCallee();
    if (callee == nullptr) {
      return true;
    }
    if (const auto* pattern =
            callee->getTemplateInstantiationPattern(/*ForDefinition=*/false)) {
      callee = pattern;
    }
    callee = callee->getCanonicalDecl();
    if (kindOf(callee).empty() || callee->getLocation().isMacroID() ||
        files_.relativeOf(callee->getLocation()).empty()) {
      return true;  // The lambdas' call operators, and what is not src/'s.
    }
    const auto& file = files_.relativeOf(call->getBeginLoc());
    if (file.empty() || !run_.emit(file)) {
      return true;
    }
    addRelation({.from_usr = usrOf(callers_.back()),
                 .to_usr = usrOf(callee),
                 .to_name = callee->getQualifiedNameAsString(),
                 .kind = "calls",
                 .file = file,
                 .line = files_.lineOf(call->getBeginLoc())});
    return true;
  }

  /** The namespaces' rows, each at the redeclaration chosen for it. */
  void finish() {
    for (const auto& [usr, chosen] : namespaces_) {
      const auto& [undocumented, file, line, decl] = chosen;
      if (run_.emit(file)) {
        run_.batch.symbols.push_back(symbolRow(*decl, "namespace", usr));
      }
    }
  }

 private:
  // A namespace's choice: documented first, then by file and line.
  using Choice = std::tuple<bool, std::string, int, const clang::NamedDecl*>;

  void noteNamespace(const clang::NamespaceDecl& ns) {
    const auto& file = files_.relativeOf(ns.getLocation());
    const auto usr = usrOf(&ns);
    if (file.empty() || usr.empty()) {
      return;
    }
    Choice candidate{context_.getRawCommentForDeclNoCache(&ns) == nullptr, file,
                     files_.lineOf(ns.getLocation()), &ns};
    auto [found, added] = namespaces_.try_emplace(usr, candidate);
    if (!added &&
        std::tie(std::get<0>(candidate), std::get<1>(candidate),
                 std::get<2>(candidate)) <
            std::tie(std::get<0>(found->second), std::get<1>(found->second),
                     std::get<2>(found->second))) {
      found->second = candidate;
    }
  }

  /** The nearest enclosing symbol's USR, or empty at the top. */
  std::string parentOf(const clang::Decl& decl) {
    for (const auto* context = decl.getDeclContext();
         context != nullptr && !context->isTranslationUnit();
         context = context->getParent()) {
      const auto* owner = clang::Decl::castFromDeclContext(context);
      if (kindOf(owner).empty()) {
        continue;
      }
      if (isa<clang::NamespaceDecl>(owner)) {
        return usrOf(owner);
      }
      return usrOf(homeOf(owner));
    }
    return {};
  }

  codeindex::SymbolRow symbolRow(const clang::NamedDecl& decl,
                                 std::string_view kind,
                                 const std::string& usr) {
    SymbolRow row{.usr = usr,
                  .kind = std::string(kind),
                  .name = decl.getNameAsString(),
                  .qualified = decl.getQualifiedNameAsString(),
                  .signature = signatureOf(decl, policy_),
                  .access = accessOf(decl),
                  .parent_usr = parentOf(decl),
                  .file = files_.relativeOf(decl.getLocation()),
                  .line = files_.lineOf(decl.getLocation())};
    if (const auto* method = dyn_cast<clang::CXXMethodDecl>(&decl)) {
      row.is_static = method->isStatic();
      row.is_virtual = method->isVirtual();
      row.is_const = method->isConst();
      row.is_override = method->size_overridden_methods() > 0;
    } else if (const auto* fn = dyn_cast<clang::FunctionDecl>(&decl)) {
      row.is_static = fn->getStorageClass() == clang::SC_Static;
    } else if (const auto* var = dyn_cast<clang::VarDecl>(&decl)) {
      row.is_static = var->isStaticDataMember() ||
                      var->getStorageClass() == clang::SC_Static;
      row.is_const = var->getType().isConstQualified();
    } else if (const auto* field = dyn_cast<clang::FieldDecl>(&decl)) {
      row.is_const = field->getType().isConstQualified();
    }
    if (const auto* comment = context_.getRawCommentForAnyRedecl(&decl)) {
      row.doc = comment->getFormattedText(context_.getSourceManager(),
                                          context_.getDiagnostics());
      row.brief = firstSentence(row.doc);
    }
    return row;
  }

  void addSymbol(const clang::NamedDecl& home, std::string_view kind,
                 const std::string& usr) {
    if (!symbols_.insert(usr).second) {
      return;
    }
    const auto& file = files_.relativeOf(home.getLocation());
    if (file.empty() || !run_.emit(file)) {
      return;
    }
    run_.batch.symbols.push_back(symbolRow(home, kind, usr));
    if (const auto* record = dyn_cast<clang::CXXRecordDecl>(&home)) {
      addBases(*record, usr, file);
    } else if (const auto* method = dyn_cast<clang::CXXMethodDecl>(&home)) {
      addOverrides(*method, usr, file);
    }
  }

  /** A target's USR when it is src/'s, else empty: only its name is kept. */
  std::string targetUsr(const clang::Decl* target) {
    if (target == nullptr || files_.relativeOf(target->getLocation()).empty()) {
      return {};
    }
    return usrOf(target);
  }

  void addBases(const clang::CXXRecordDecl& record, const std::string& usr,
                const std::string& file) {
    for (const auto& base : record.bases()) {
      RelationRow row{.from_usr = usr,
                      .kind = "base",
                      .file = file,
                      .line = files_.lineOf(base.getBeginLoc())};
      if (const auto* target = base.getType()->getAsCXXRecordDecl()) {
        if (const auto* spec =
                dyn_cast<clang::ClassTemplateSpecializationDecl>(target);
            spec != nullptr &&
            implicitInstance(spec->getSpecializationKind())) {
          target = spec->getSpecializedTemplate()->getTemplatedDecl();
        }
        row.to_name = target->getQualifiedNameAsString();
        row.to_usr = targetUsr(homeOf(target));
      } else {
        row.to_name = base.getType().getAsString(policy_);
      }
      addRelation(std::move(row));
    }
  }

  void addOverrides(const clang::CXXMethodDecl& method, const std::string& usr,
                    const std::string& file) {
    for (const auto* base : method.overridden_methods()) {
      addRelation({.from_usr = usr,
                   .to_usr = targetUsr(base->getCanonicalDecl()),
                   .to_name = base->getQualifiedNameAsString(),
                   .kind = "override",
                   .file = file,
                   .line = files_.lineOf(method.getLocation())});
    }
  }

  void addDefinition(const clang::NamedDecl& decl, const clang::NamedDecl& home,
                     const std::string& usr) {
    bool definition = false;
    if (const auto* fn = dyn_cast<clang::FunctionDecl>(&decl)) {
      definition = fn->isThisDeclarationADefinition();
    } else if (const auto* var = dyn_cast<clang::VarDecl>(&decl)) {
      definition =
          var->isThisDeclarationADefinition() == clang::VarDecl::Definition;
    }
    if (!definition || &decl == &home) {
      return;
    }
    const auto& file = files_.relativeOf(decl.getLocation());
    const int line = files_.lineOf(decl.getLocation());
    if (file.empty() || !run_.emit(file) ||
        !definitions_.insert({usr, file, line}).second) {
      return;
    }
    run_.batch.definitions.push_back({.usr = usr, .file = file, .line = line});
  }

  void addRelation(RelationRow row) {
    if (row.from_usr.empty() ||
        !relations_
             .insert({row.from_usr, row.to_usr, row.to_name, row.kind, row.file,
                      row.line})
             .second) {
      return;
    }
    run_.batch.relations.push_back(std::move(row));
  }

  clang::ASTContext& context_;
  Run& run_;
  Files& files_;
  clang::PrintingPolicy policy_;
  std::vector<const clang::Decl*> callers_;
  std::set<std::string> symbols_;
  std::set<std::tuple<std::string, std::string, int>> definitions_;
  std::set<std::tuple<std::string, std::string, std::string, std::string,
                      std::string, int>>
      relations_;
  std::map<std::string, Choice> namespaces_;
};

class Consumer : public clang::ASTConsumer {
 public:
  explicit Consumer(Run& run) : run_(run) {}

  bool shouldSkipFunctionBody(clang::Decl* decl) override {
    try {
      const auto& file = run_.files->relativeOf(decl->getLocation());
      return file.empty() || !run_.emit(file);
    } catch (...) {
      return true;
    }
  }

  void HandleTranslationUnit(clang::ASTContext& context) override {
    try {
      Collector collector(context, run_);
      collector.TraverseDecl(context.getTranslationUnitDecl());
      collector.finish();
      collectIncludes(context.getSourceManager());
    } catch (const std::exception& error) {
      run_.batch.errors.push_back(run_.unit.file +
                                  ": codeindex: " + error.what());
    } catch (...) {
      run_.batch.errors.push_back(run_.unit.file + ": codeindex failed");
    }
  }

 private:
  void collectIncludes(const clang::SourceManager& sources) {
    std::set<std::string> found;
    for (auto it = sources.fileinfo_begin(); it != sources.fileinfo_end();
         ++it) {
      const auto& file = run_.files->relative(it->first);
      if (!file.empty() && file != run_.unit.file) {
        found.insert(file);
      }
    }
    run_.batch.includes.assign(found.begin(), found.end());
  }

  Run& run_;
};

class Action : public clang::ASTFrontendAction {
 public:
  explicit Action(Run& run) : run_(run) {}

 protected:
  bool BeginInvocation(clang::CompilerInstance& compiler) override {
    // Bodies are read only where Consumer::shouldSkipFunctionBody says so.
    compiler.getFrontendOpts().SkipFunctionBodies = true;
    return true;
  }

  std::unique_ptr<clang::ASTConsumer> CreateASTConsumer(
      clang::CompilerInstance& compiler, llvm::StringRef /*file*/) override {
    try {
      run_.files =
          std::make_unique<Files>(run_.root, compiler.getSourceManager());
      return std::make_unique<Consumer>(run_);
    } catch (...) {
      run_.batch.errors.push_back(run_.unit.file + ": codeindex failed");
      return nullptr;
    }
  }

 private:
  Run& run_;
};

/** Keeps each error as `file:line: message`, and prints nothing. */
class Errors : public clang::DiagnosticConsumer {
 public:
  explicit Errors(Run& run) : run_(run) {}

  void HandleDiagnostic(clang::DiagnosticsEngine::Level level,
                        const clang::Diagnostic& info) override {
    DiagnosticConsumer::HandleDiagnostic(level, info);
    if (level < clang::DiagnosticsEngine::Error) {
      return;
    }
    try {
      llvm::SmallString<256> message;
      info.FormatDiagnostic(message);
      std::string where = run_.unit.file;
      if (info.hasSourceManager() && info.getLocation().isValid()) {
        const auto& sources = info.getSourceManager();
        const auto presumed =
            sources.getPresumedLoc(sources.getExpansionLoc(info.getLocation()));
        if (presumed.isValid()) {
          where = shortName(presumed.getFilename()) + ":" +
                  std::to_string(presumed.getLine());
        }
      }
      run_.batch.errors.push_back(where + ": " + std::string(message));
    } catch (...) {
      ++untold_;  // Told by parseUnit as a count, once Clang is done.
    }
  }

  /** The errors whose text could not be kept. */
  int untold() const { return untold_; }

 private:
  std::string shortName(std::string_view file) const {
    const auto relative =
        fs::path(file).lexically_normal().lexically_relative(run_.root);
    const auto name = relative.generic_string();
    return name.empty() || name.starts_with("..") ? std::string(file) : name;
  }

  Run& run_;
  int untold_ = 0;
};

}  // namespace

Batch parseUnit(const Unit& unit, const fs::path& root, const Emit& emit) {
  const auto start = std::chrono::steady_clock::now();
  Batch batch{.tu = unit.file};
  Run run{.unit = unit, .root = root, .emit = emit, .batch = batch};
  // The physical file system keeps its own working directory: the real one
  // would change the process's, under every other thread's parse.
  const auto files = llvm::makeIntrusiveRefCnt<clang::FileManager>(
      clang::FileSystemOptions(),
      llvm::IntrusiveRefCntPtr<llvm::vfs::FileSystem>(
          llvm::vfs::createPhysicalFileSystem()));
  Errors errors(run);
  clang::tooling::ToolInvocation invocation(
      unit.args, std::make_unique<Action>(run), files.get());
  invocation.setDiagnosticConsumer(&errors);
  const bool ran = invocation.run();
  if (errors.untold() > 0) {
    batch.errors.push_back(unit.file + ": " + std::to_string(errors.untold()) +
                           " more errors could not be kept");
  }
  if (!ran && batch.errors.empty()) {
    batch.errors.push_back(unit.file + ": the parse did not run");
  }
  batch.parse_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now() - start)
                       .count();
  return batch;
}

std::string firstSentence(std::string_view text) {
  std::string sentence;
  bool code = false;
  bool space = false;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (std::isspace(static_cast<unsigned char>(c)) != 0) {
      space = !sentence.empty();
      continue;
    }
    if (space) {
      sentence += ' ';
      space = false;
    }
    sentence += c;
    if (c == '`') {
      code = !code;
    } else if (!code && (c == '.' || c == '!' || c == '?') &&
               (i + 1 == text.size() ||
                std::isspace(static_cast<unsigned char>(text[i + 1])) != 0)) {
      break;
    }
  }
  return sentence;
}

}  // namespace codeindex
