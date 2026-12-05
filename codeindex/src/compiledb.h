// SPDX-License-Identifier: BSD-3-Clause

#ifndef CODEINDEX_COMPILEDB_H
#define CODEINDEX_COMPILEDB_H

#include <filesystem>
#include <string>
#include <vector>

namespace codeindex {

/**
 * One file of `src/` to parse, with the command the app's build compiles it
 * with (a unity block's member carries its block's command).
 */
struct Unit {
  std::string file; /**< Relative to the repository, `src/x.cpp`. */
  std::filesystem::path absolute; /**< The local root plus `file`. */
  /** The whole command line, the compiler first and the file last. */
  std::vector<std::string> args;
};

/**
 * The units of `src/` in a clangd compile database (`<build>/clangd/`). An
 * entry's root is its `directory`'s parent, which strips the native rootfs
 * prefix; entries outside `src/` (the PCH's) are left out.
 */
std::vector<Unit> loadUnits(const std::filesystem::path& compileCommands,
                            const std::filesystem::path& root);

/**
 * The command line for a syntax-only parse: without the output, the
 * dependency file and the precompiled header (the textual `-include` of its
 * header stays), with no warnings and with this Clang's resource directory.
 */
std::vector<std::string> adjustArgs(std::vector<std::string> args);

/**
 * What makes the database older than `src/`: one warning per tracked `.cpp`
 * with no unit, and one when the database is older than the newest tracked
 * file. `tracked` is relative to `root` (`git ls-files src`).
 */
std::vector<std::string> staleness(const std::vector<Unit>& units,
                                   const std::filesystem::path& compileCommands,
                                   const std::filesystem::path& root,
                                   const std::vector<std::string>& tracked);

/**
 * The `build*` folder in `root`'s `build/` (every build dir is there since
 * 2026-12-03) whose `clangd/compile_commands.json` is the newest, or an
 * empty path when there is none.
 */
std::filesystem::path freshestBuild(const std::filesystem::path& root);

}  // namespace codeindex

#endif  // CODEINDEX_COMPILEDB_H
