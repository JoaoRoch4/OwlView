// SPDX-License-Identifier: BSD-3-Clause

#ifndef CODEINDEX_PARSER_H
#define CODEINDEX_PARSER_H

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

#include "batch.h"
#include "compiledb.h"

namespace codeindex {

/**
 * Parses one unit with its own arguments and reads the symbols, the
 * definitions and the relations written in `src/`. `emit` gets a path
 * relative to `root` and says which files' rows the batch keeps: a symbol
 * by its declaration's file, a definition by its own and a relation by the
 * file it is written in. A parse error is kept in the batch, and the rest of
 * the unit is still read.
 */
Batch parseUnit(const Unit& unit, const std::filesystem::path& root,
                const std::function<bool(const std::string&)>& emit);

/**
 * The first sentence of a doc comment: up to the first `.`, `!` or `?`
 * followed by a space or the end, skipping those between backticks, with
 * each run of whitespace made one space.
 */
std::string firstSentence(std::string_view text);

}  // namespace codeindex

#endif  // CODEINDEX_PARSER_H
