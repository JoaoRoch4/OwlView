// SPDX-License-Identifier: BSD-3-Clause

#ifndef CODEINDEX_BATCH_H
#define CODEINDEX_BATCH_H

#include <cstdint>
#include <string>
#include <vector>

#include "records.h"

namespace codeindex {

/**
 * What one parse of a unit found, for the rows of the files it was allowed
 * to emit. Every path is relative to the repository.
 */
struct Batch {
  std::string tu; /**< The unit, `src/x.cpp`. */
  std::vector<SymbolRow> symbols;
  std::vector<DefinitionRow> definitions;
  std::vector<RelationRow> relations;
  /** The files of `src/` the unit includes, itself left out. */
  std::vector<std::string> includes;
  /** One `file:line: message` per parse error. */
  std::vector<std::string> errors;
  std::int64_t parse_ms = 0;
};

}  // namespace codeindex

#endif  // CODEINDEX_BATCH_H
