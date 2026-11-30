// SPDX-License-Identifier: BSD-3-Clause

// `codeindex index`: src/ into the database, rereading only what changed.

#ifndef CODEINDEX_INDEXER_H
#define CODEINDEX_INDEXER_H

#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include "memorymanagement.h"

namespace codeindex {

/** What `codeindex index` was asked. */
struct IndexOptions {
  std::filesystem::path root;  /**< The repository. */
  std::filesystem::path build; /**< The app's build folder. */
  std::filesystem::path db;    /**< The database. */
  int jobs = 2;      /**< Readers wanted; the memory may allow fewer. */
  bool full = false; /**< Reads every unit again. */
};

/** What a run did, printed as JSON on stdout. */
struct IndexReport {
  int units = 0;    /**< Units in the compile database. */
  int reparsed = 0; /**< Units read and written by this run. */
  int skipped = 0;  /**< Units that, with their headers, hadn't changed. */
  int symbols = 0;  /**< Symbol rows this run wrote. */
  int jobs = 0;     /**< Readers the memory allowed. */
  double seconds = 0;
  std::vector<std::string> removed;  /**< Known files that are gone. */
  std::vector<std::string> errors;   /**< Parse errors, `file:line: message`. */
  bool interrupted = false;          /**< SIGINT came: exit 130. */
  std::vector<std::string> warnings; /**< Why the database may be stale. */
};

/** The build lacks what the index reads; what() says how to make it. */
class MissingBuild : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

/**
 * Throws MissingBuild without `<build>/clangd/compile_commands.json` or
 * `<build>/MediaPlayerApp_autogen/include`.
 */
void requireBuild(const std::filesystem::path& build);

/**
 * Indexes the units of `options.build`'s compile database into the Store
 * `memory` holds: N readers parse the changed units, the calling thread
 * writes one transaction per unit. SIGINT stops the readers; what was
 * written stays, and the next run reads the rest.
 */
IndexReport runIndex(const IndexOptions& options, MemoryManagement& memory);

}  // namespace codeindex

#endif  // CODEINDEX_INDEXER_H
