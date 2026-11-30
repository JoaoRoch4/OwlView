// SPDX-License-Identifier: BSD-3-Clause

#include "signature.h"

#include <clang/AST/Decl.h>
#include <clang/AST/DeclCXX.h>
#include <clang/AST/PrettyPrinter.h>
#include <clang/Basic/Specifiers.h>
#include <llvm/ADT/StringExtras.h>

#include <string>

namespace codeindex {
namespace {

using clang::dyn_cast;
using clang::isa;

std::string typeOf(clang::QualType type, const clang::PrintingPolicy& policy) {
  return type.getAsString(policy);
}

std::string function(const clang::FunctionDecl& decl,
                     const clang::PrintingPolicy& policy) {
  std::string text;
  if (!isa<clang::CXXConstructorDecl, clang::CXXDestructorDecl,
           clang::CXXConversionDecl>(decl)) {
    text += typeOf(decl.getReturnType(), policy) + " ";
  }
  text += decl.getNameAsString() + "(";
  for (unsigned i = 0; i < decl.getNumParams(); ++i) {
    const auto* param = decl.getParamDecl(i);
    if (i > 0) {
      text += ", ";
    }
    text += typeOf(param->getType(), policy);
    if (!param->getName().empty()) {
      text += " " + param->getNameAsString();
    }
  }
  if (decl.isVariadic()) {
    text += decl.getNumParams() > 0 ? ", ..." : "...";
  }
  text += ")";
  if (const auto* method = dyn_cast<clang::CXXMethodDecl>(&decl)) {
    if (method->isConst()) {
      text += " const";
    }
    if (method->isVolatile()) {
      text += " volatile";
    }
    if (method->getRefQualifier() == clang::RQ_LValue) {
      text += " &";
    } else if (method->getRefQualifier() == clang::RQ_RValue) {
      text += " &&";
    }
  }
  return text;
}

std::string record(const clang::CXXRecordDecl& decl,
                   const clang::PrintingPolicy& policy) {
  std::string text = decl.getKindName().str() + " " + decl.getNameAsString();
  if (!decl.hasDefinition()) {
    return text;
  }
  bool first = true;
  for (const auto& base : decl.bases()) {
    text += first ? " : " : ", ";
    first = false;
    if (base.isVirtual()) {
      text += "virtual ";
    }
    text += clang::getAccessSpelling(base.getAccessSpecifier()).str() + " ";
    text += typeOf(base.getType(), policy);
  }
  return text;
}

std::string enumeration(const clang::EnumDecl& decl,
                        const clang::PrintingPolicy& policy) {
  std::string text = "enum";
  if (decl.isScoped()) {
    text += decl.isScopedUsingClassTag() ? " class" : " struct";
  }
  text += " " + decl.getNameAsString();
  if (decl.getIntegerTypeSourceInfo() != nullptr) {
    text += " : " + typeOf(decl.getIntegerType(), policy);
  }
  return text;
}

}  // namespace

std::string signatureOf(const clang::NamedDecl& decl,
                        const clang::PrintingPolicy& policy) {
  if (const auto* fn = dyn_cast<clang::FunctionDecl>(&decl)) {
    return function(*fn, policy);
  }
  if (const auto* cls = dyn_cast<clang::CXXRecordDecl>(&decl)) {
    return record(*cls, policy);
  }
  if (const auto* enumDecl = dyn_cast<clang::EnumDecl>(&decl)) {
    return enumeration(*enumDecl, policy);
  }
  if (const auto* enumerator = dyn_cast<clang::EnumConstantDecl>(&decl)) {
    return enumerator->getNameAsString() + " = " +
           llvm::toString(enumerator->getInitVal(), 10);
  }
  if (const auto* alias = dyn_cast<clang::TypedefNameDecl>(&decl)) {
    return "using " + alias->getNameAsString() + " = " +
           typeOf(alias->getUnderlyingType(), policy);
  }
  if (const auto* ns = dyn_cast<clang::NamespaceDecl>(&decl)) {
    return std::string(ns->isInline() ? "inline " : "") + "namespace " +
           ns->getNameAsString();
  }
  if (const auto* value = dyn_cast<clang::ValueDecl>(&decl)) {
    return typeOf(value->getType(), policy) + " " + value->getNameAsString();
  }
  return decl.getNameAsString();
}

}  // namespace codeindex
