// SPDX-License-Identifier: BSD-3-Clause

#include "compiledb.h"

#include <clang/Tooling/JSONCompilationDatabase.h>

#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace codeindex {
namespace {

namespace fs = std::filesystem;

/** A folder path without a trailing separator, so its parent is the parent. */
fs::path folder(const std::string& path) {
  auto dir = fs::path(path).lexically_normal();
  return dir.has_filename() ? dir : dir.parent_path();
}

/** Flags dropped alone, and flags dropped with the value after them. */
constexpr std::string_view kDropped[] = {"-c", "-MD", "-MMD", "-Winvalid-pch",
                                         "-fpch-instantiate-templates"};
constexpr std::string_view kDroppedWithValue[] = {"-o", "-MT", "-MF", "-MQ"};
/** Flags given to cc1 through -Xclang that a syntax-only parse can't use. */
constexpr std::string_view kDroppedXclang[] = {"-fno-pch-timestamp",
                                               "-emit-pch"};

bool isOneOf(std::string_view arg, const auto& list) {
  for (const auto item : list) {
    if (arg == item) {
      return true;
    }
  }
  return false;
}

}  // namespace

std::vector<Unit> loadUnits(const fs::path& compileCommands,
                            const fs::path& root) {
  std::string error;
  const auto database = clang::tooling::JSONCompilationDatabase::loadFromFile(
      compileCommands.string(), error,
      clang::tooling::JSONCommandLineSyntax::Gnu);
  if (!database) {
    throw std::runtime_error(
        std::format("{}: {}", compileCommands.string(), error));
  }
  std::vector<Unit> units;
  std::set<std::string> seen;
  for (auto& command : database->getAllCompileCommands()) {
    const auto directory = folder(command.Directory);
    auto file = fs::path(command.Filename);
    if (file.is_relative()) {
      file = directory / file;
    }
    // The build folder's parent is the repository as the build saw it, with
    // the native rootfs prefix when the build ran on Termux.
    auto relative =
        file.lexically_normal().lexically_relative(directory.parent_path());
    auto name = relative.generic_string();
    if (!name.starts_with("src/") || !seen.insert(name).second) {
      continue;
    }
    units.push_back({.file = name,
                     .absolute = root / relative,
                     .args = std::move(command.CommandLine)});
  }
  return units;
}

std::vector<std::string> adjustArgs(std::vector<std::string> args) {
  std::vector<std::string> kept;
  kept.reserve(args.size() + 4);
  for (std::size_t i = 0; i < args.size(); ++i) {
    const std::string_view arg = args[i];
    if (isOneOf(arg, kDropped)) {
      continue;
    }
    if (isOneOf(arg, kDroppedWithValue)) {
      ++i;
      continue;
    }
    if (arg == "-Xclang" && i + 1 < args.size()) {
      const std::string_view next = args[i + 1];
      if (next == "-include-pch") {
        i += 3;  // -Xclang -include-pch -Xclang <file>.pch
        continue;
      }
      if (isOneOf(next, kDroppedXclang)) {
        ++i;
        continue;
      }
    }
    kept.push_back(std::move(args[i]));
  }
  kept.emplace_back("-fsyntax-only");
  kept.emplace_back("-w");
  kept.emplace_back("-Wno-unknown-warning-option");
  kept.emplace_back("-resource-dir=" CODEINDEX_RESOURCE_DIR);
  return kept;
}

std::vector<std::string> staleness(const std::vector<Unit>& units,
                                   const fs::path& compileCommands,
                                   const fs::path& root,
                                   const std::vector<std::string>& tracked) {
  std::set<std::string> known;
  for (const auto& unit : units) {
    known.insert(unit.file);
  }
  std::vector<std::string> warnings;
  std::optional<std::pair<fs::file_time_type, std::string>> newest;
  for (const auto& file : tracked) {
    if (file.ends_with(".cpp") && !known.contains(file)) {
      warnings.push_back(
          std::format("{} has no entry in {}: build the app to index it", file,
                      compileCommands.string()));
    }
    std::error_code error;
    const auto when = fs::last_write_time(root / file, error);
    if (!error && (!newest || when > newest->first)) {
      newest = {when, file};
    }
  }
  if (newest && newest->first > fs::last_write_time(compileCommands)) {
    warnings.push_back(
        std::format("{} is older than {}: build the app to refresh it",
                    compileCommands.string(), newest->second));
  }
  return warnings;
}

fs::path freshestBuild(const fs::path& root) {
  std::optional<std::pair<fs::file_time_type, fs::path>> freshest;
  std::error_code error;
  for (const auto& entry : fs::directory_iterator(root / "build", error)) {
    if (!entry.is_directory() ||
        !entry.path().filename().string().starts_with("build")) {
      continue;
    }
    const auto database = entry.path() / "clangd" / "compile_commands.json";
    std::error_code missing;
    const auto when = fs::last_write_time(database, missing);
    if (!missing && (!freshest || when > freshest->first)) {
      freshest = {when, entry.path()};
    }
  }
  return freshest ? freshest->second : fs::path();
}

}  // namespace codeindex
