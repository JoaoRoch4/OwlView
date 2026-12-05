// SPDX-License-Identifier: BSD-3-Clause

#include "metatypes.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <rfl/DefaultIfMissing.hpp>
#include <rfl/Rename.hpp>
#include <rfl/json.hpp>
#include <rfl/yaml.hpp>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace codeindex {
namespace {

namespace fs = std::filesystem;

// moc's metatypes, only the keys read here: the others are ignored, and a key
// an entry doesn't have is left at its default (rfl::DefaultIfMissing).

struct Argument {
  std::string name;
  std::string type;
};

struct Method {
  std::string name;
  std::string returnType;
  std::vector<Argument> arguments;
  int lineNumber = 0;
};

struct Property {
  std::string name;
  std::string type;
  std::string read;
  std::string write;
  std::string notify;
  bool constant = false;
  rfl::Rename<"final", bool> isFinal = false;
  int lineNumber = 0;
};

struct ClassInfo {
  std::string name;
  std::string value;
};

struct Class {
  std::string className;
  std::string qualifiedClassName;
  int lineNumber = 0;
  std::vector<ClassInfo> classInfos;
  std::vector<Property> properties;
  std::vector<Method> signals;
  std::vector<Method> slots;
  std::vector<Method> methods;
};

struct Entry {
  std::string inputFile; /**< The header's file name alone. */
  std::vector<Class> classes;
};

std::string slurp(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) {
    throw std::runtime_error(file.string() + ": can't be read");
  }
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

/** The `src/` file moc names by its file name alone, each looked up once. */
class Headers {
 public:
  explicit Headers(fs::path root) : root_(std::move(root)) {}

  const std::string& find(const std::string& name) {
    auto [found, added] = files_.try_emplace(name);
    if (added && !name.empty()) {
      found->second = search(name);
    }
    return found->second;
  }

 private:
  /** `src/<name>`, else the first file of that name deeper in `src/`. */
  std::string search(const std::string& name) const {
    std::error_code error;
    if (fs::is_regular_file(root_ / "src" / name, error)) {
      return "src/" + name;
    }
    std::vector<std::string> matches;
    // Directory links aren't followed: the tree can point back at itself.
    for (fs::recursive_directory_iterator
             it(root_ / "src", fs::directory_options::skip_permission_denied,
                error),
         end;
         !error && it != end; it.increment(error)) {
      if (it->path().filename() == name && it->is_regular_file(error)) {
        matches.push_back(
            it->path().lexically_relative(root_).generic_string());
      }
    }
    return matches.empty() ? std::string() : std::ranges::min(matches);
  }

  fs::path root_;
  std::map<std::string, std::string> files_;
};

std::string qmlNameOf(const Class& cls) {
  for (const auto& info : cls.classInfos) {
    if (info.name == "QML.Element") {
      return info.value == "auto" ? cls.className : info.value;
    }
  }
  return {};
}

/** `name(type a, type b)`, as the members' rows name a method. */
std::string signatureOf(const Method& method) {
  std::string text = method.name + "(";
  for (std::size_t i = 0; i < method.arguments.size(); ++i) {
    const auto& argument = method.arguments[i];
    if (i > 0) {
      text += ", ";
    }
    text += argument.type;
    if (!argument.name.empty()) {
      text += " " + argument.name;
    }
  }
  return text + ")";
}

void addMethods(const std::vector<Method>& methods, const char* kind,
                const QtTypeRow& owner, QtRows& rows) {
  for (const auto& method : methods) {
    rows.members.push_back({.owner = owner.qualified,
                            .kind = kind,
                            .name = signatureOf(method),
                            .type = method.returnType,
                            .file = owner.file,
                            .line = method.lineNumber});
  }
}

/** The file's entries: YAML by a `.yaml` or `.yml` name, else moc's JSON. */
rfl::Result<std::vector<Entry>> entriesOf(const fs::path& file) {
  const auto text = slurp(file);
  const auto extension = file.extension();
  if (extension == ".yaml" || extension == ".yml") {
    return rfl::yaml::read<std::vector<Entry>, rfl::DefaultIfMissing>(text);
  }
  return rfl::json::read<std::vector<Entry>, rfl::DefaultIfMissing>(text);
}

}  // namespace

QtRows readMetatypes(const fs::path& file, const fs::path& root) {
  const auto entries = entriesOf(file);
  if (!entries) {
    throw std::runtime_error(
        file.string() + ": not moc's metatypes: " + entries.error().what());
  }
  QtRows rows;
  Headers headers(root);
  for (const auto& entry : *entries) {
    for (const auto& cls : entry.classes) {
      const auto& type = rows.types.emplace_back(QtTypeRow{
          .qualified = cls.qualifiedClassName.empty() ? cls.className
                                                      : cls.qualifiedClassName,
          .qml_name = qmlNameOf(cls),
          .file = headers.find(entry.inputFile),
          .line = cls.lineNumber});
      for (const auto& property : cls.properties) {
        rows.members.push_back({.owner = type.qualified,
                                .kind = "property",
                                .name = property.name,
                                .type = property.type,
                                .read = property.read,
                                .write = property.write,
                                .notify = property.notify,
                                .file = type.file,
                                .line = property.lineNumber,
                                .constant = property.constant,
                                .is_final = property.isFinal()});
      }
      addMethods(cls.signals, "signal", type, rows);
      addMethods(cls.slots, "slot", type, rows);
      addMethods(cls.methods, "invokable", type, rows);
    }
  }
  return rows;
}

}  // namespace codeindex
