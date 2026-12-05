// SPDX-License-Identifier: BSD-3-Clause

#include <CLI/CLI.hpp>
#include <exception>
#include <filesystem>
#include <print>
#include <rfl/json.hpp>
#include <string>

#include "compiledb.h"
#include "indexer.h"
#include "memorymanagement.h"
#include "sqlitestore.h"
#include "store.h"
#include "version.h"

namespace {

namespace fs = std::filesystem;

/**
 * `codeindex index`: the report as JSON on stdout; 0 when it ended, 1 on an
 * error or a build to make first, 130 after SIGINT.
 */
int indexCommand(const codeindex::IndexOptions& options) {
  try {
    codeindex::requireBuild(options.build);
    if (options.db.has_parent_path()) {
      fs::create_directories(options.db.parent_path());
    }
    codeindex::MemoryManagement memory;
    memory.Adopt<codeindex::Store>("store", codeindex::openSqlite(options.db));
    const codeindex::IndexReport report = codeindex::runIndex(options, memory);
    std::println("{}", rfl::json::write(report));
    return report.interrupted ? 130 : 0;
  } catch (const codeindex::MissingBuild& error) {
    std::println(stderr, "{}", error.what());
  } catch (const std::exception& error) {
    std::println(stderr, "codeindex index: {}", error.what());
  }
  return 1;
}

}  // namespace

int main(int argc, char** argv) {
  CLI::App app{"Reads OwlView's C++ through Clang into a database"};
  app.set_version_flag("--version", codeindex::version());
  app.require_subcommand(0, 1);

  std::string root = ".";
  std::string build;
  std::string db;
  int jobs = 2;
  bool full = false;
  CLI::App* index = app.add_subcommand(
      "index", "Reads src/ into the database, only what changed since");
  index->add_option("--root", root, "The repository")->capture_default_str();
  index->add_option("--build", build,
                    "The app's build folder (default: the build* whose "
                    "clangd/compile_commands.json is the newest)");
  index->add_option("--db", db,
                    "The database (default: <root>/.cache/codeindex/index.db)");
  index
      ->add_option("--jobs", jobs,
                   "Readers wanted; the free memory may allow fewer, and "
                   "never more than 3")
      ->check(CLI::PositiveNumber)
      ->capture_default_str();
  index->add_flag("--full", full, "Reads every unit again");

  try {
    app.parse(argc, argv);
  } catch (const CLI::ParseError& error) {
    return app.exit(error) == 0 ? 0 : 1;
  }
  if (!index->parsed()) {
    std::println("{}", app.help());
    return 0;
  }

  codeindex::IndexOptions options{
      .root = fs::weakly_canonical(fs::absolute(root)),
      .jobs = jobs,
      .full = full};
  options.build = build.empty() ? codeindex::freshestBuild(options.root)
                                : fs::absolute(build);
  if (options.build.empty()) {
    options.build = options.root / "build";
  }
  options.db = db.empty() ? options.root / ".cache" / "codeindex" / "index.db"
                          : fs::absolute(db);
  return indexCommand(options);
}
