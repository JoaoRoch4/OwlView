// SPDX-License-Identifier: BSD-3-Clause

// The two libraries everything else stands on: SQLite with FTS5 (through
// sqlgen) and Clang's LibTooling with its own builtin headers.

#include <clang/Frontend/FrontendActions.h>
#include <clang/Tooling/Tooling.h>

#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <sqlgen/sqlite.hpp>
#include <string>
#include <vector>

#include "version.h"

TEST_CASE("sqlite has fts5") {
  auto conn = sqlgen::sqlite::connect(":memory:");
  REQUIRE(conn);
  const auto result =
      conn.value()->execute("CREATE VIRTUAL TABLE t USING fts5(a)");
  INFO((result ? std::string() : result.error().what()));
  REQUIRE(result);
}

TEST_CASE("libclang parses with its builtin headers") {
  // <stddef.h> comes from Clang's resource directory, so a wrong
  // CODEINDEX_RESOURCE_DIR fails here.
  const std::vector<std::string> args = {
      "-std=c++23", "-resource-dir=" CODEINDEX_RESOURCE_DIR};
  REQUIRE(clang::tooling::runToolOnCodeWithArgs(
      std::make_unique<clang::SyntaxOnlyAction>(),
      "#include <stddef.h>\nsize_t f();", args));
}

TEST_CASE("the version names the clang it was built with") {
  REQUIRE(codeindex::version().starts_with("codeindex 0.1.0 (clang 22."));
}
