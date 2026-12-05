// SPDX-License-Identifier: BSD-3-Clause

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "compiledb.h"

namespace {

namespace fs = std::filesystem;

const fs::path kFixture =
    fs::path(CODEINDEX_FIXTURES) / "compile_commands.json";

bool has(const std::vector<std::string>& args, const std::string& arg) {
  return std::ranges::contains(args, arg);
}

bool anyContains(const std::vector<std::string>& args,
                 const std::string& part) {
  return std::ranges::any_of(
      args, [&](const std::string& arg) { return arg.contains(part); });
}

/** An empty folder of its own per test. */
fs::path freshDir(const std::string& name) {
  const auto dir = fs::temp_directory_path() / "codeindex-tests" / name;
  fs::remove_all(dir);
  fs::create_directories(dir);
  return dir;
}

void touch(const fs::path& file, fs::file_time_type when) {
  fs::create_directories(file.parent_path());
  std::ofstream(file) << "x\n";
  fs::last_write_time(file, when);
}

}  // namespace

TEST_CASE("units are src only, relative", "[compiledb]") {
  const auto units = codeindex::loadUnits(kFixture, "/x/root");
  REQUIRE(units.size() == 2);
  REQUIRE(units[0].file == "src/thumbservice.cpp");
  REQUIRE(units[0].absolute == fs::path("/x/root/src/thumbservice.cpp"));
  REQUIRE(units[1].file == "src/reduce/render.cpp");
  REQUIRE(units[1].absolute == fs::path("/x/root/src/reduce/render.cpp"));
}

TEST_CASE("the command is split like a shell", "[compiledb]") {
  const auto units = codeindex::loadUnits(kFixture, "/x/root");
  REQUIRE(has(units[0].args, R"(-DAPP_NAME="Owl View")"));
  REQUIRE(units[0].args.front().ends_with("/bin/clang++"));
  REQUIRE(units[0].args.back().ends_with("/src/thumbservice.cpp"));
}

TEST_CASE("pch and outputs are dropped", "[compiledb]") {
  const auto units = codeindex::loadUnits(kFixture, "/x/root");
  const auto args = codeindex::adjustArgs(units[0].args);
  for (const auto* gone : {"-include-pch", "-o", "-MF", "-MT", "-MD", "-c",
                           "-Winvalid-pch", "-fno-pch-timestamp"}) {
    INFO(gone);
    REQUIRE_FALSE(has(args, gone));
  }
  REQUIRE_FALSE(anyContains(args, ".pch"));
  REQUIRE_FALSE(anyContains(args, ".o.d"));
  REQUIRE(has(args, "-fsyntax-only"));
  REQUIRE(has(args, "-w"));
  REQUIRE(has(args, "-resource-dir=" CODEINDEX_RESOURCE_DIR));
  // The PCH's header is still read, as text.
  const auto include = std::ranges::find(args, "-include");
  REQUIRE(include != args.end());
  REQUIRE(std::next(include) != args.end());
  REQUIRE(*std::prev(include) == "-Xclang");
  REQUIRE(std::next(include, 2)->ends_with("/cmake_pch.hxx"));
  // Every include path, define and the input stay.
  for (const auto& arg : units[0].args) {
    if (arg.starts_with("-I") || arg.starts_with("-D") ||
        arg.starts_with("--sysroot") || arg.ends_with(".cpp")) {
      INFO(arg);
      REQUIRE(has(args, arg));
    }
  }
  REQUIRE(has(args, "-isystem"));
  REQUIRE(args.front() == units[0].args.front());
}

TEST_CASE("a cpp with no entry is reported", "[compiledb]") {
  const auto root = freshDir("stale-missing");
  const auto now = fs::file_time_type::clock::now();
  touch(root / "src/thumbservice.cpp", now - std::chrono::hours(2));
  touch(root / "src/newthing.cpp", now - std::chrono::hours(2));
  touch(root / "src/newthing.h", now - std::chrono::hours(2));
  const auto db = root / "build/build-no-op/clangd/compile_commands.json";
  touch(db, now - std::chrono::hours(1));
  const auto units = codeindex::loadUnits(kFixture, root);

  const auto warnings = codeindex::staleness(
      units, db, root,
      {"src/thumbservice.cpp", "src/newthing.cpp", "src/newthing.h"});
  REQUIRE(warnings.size() == 1);
  REQUIRE(warnings[0].contains("src/newthing.cpp"));
}

TEST_CASE("an older database is reported", "[compiledb]") {
  const auto root = freshDir("stale-older");
  const auto now = fs::file_time_type::clock::now();
  touch(root / "src/thumbservice.cpp", now - std::chrono::hours(2));
  touch(root / "src/reduce/render.cpp", now - std::chrono::hours(2));
  touch(root / "src/thumbservice.h", now);
  const auto db = root / "build/build-no-op/clangd/compile_commands.json";
  touch(db, now - std::chrono::hours(1));
  const auto units = codeindex::loadUnits(kFixture, root);

  const auto warnings = codeindex::staleness(
      units, db, root,
      {"src/thumbservice.cpp", "src/reduce/render.cpp", "src/thumbservice.h"});
  REQUIRE(warnings.size() == 1);
  REQUIRE(warnings[0].contains("src/thumbservice.h"));
}

TEST_CASE("the freshest build folder is the default", "[compiledb]") {
  const auto root = freshDir("freshest");
  const auto now = fs::file_time_type::clock::now();
  touch(root / "build/build-no-op/clangd/compile_commands.json",
        now - std::chrono::hours(3));
  touch(root / "build/build-debug/clangd/compile_commands.json", now);
  touch(root / "build/build-max/other.txt", now + std::chrono::hours(1));
  touch(root / "build/notbuild/clangd/compile_commands.json",
        now + std::chrono::hours(1));
  // The old layout's, beside build/: no longer looked at.
  touch(root / "build-old/clangd/compile_commands.json",
        now + std::chrono::hours(2));
  REQUIRE(codeindex::freshestBuild(root) == root / "build/build-debug");
  REQUIRE(codeindex::freshestBuild(freshDir("nobuild")).empty());
}
