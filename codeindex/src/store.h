// SPDX-License-Identifier: BSD-3-Clause

#ifndef CODEINDEX_STORE_H
#define CODEINDEX_STORE_H

#include <string>
#include <vector>

#include "records.h"

namespace codeindex {

/**
 * Where the index keeps its rows. One class per database: SQLite now
 * (openSqlite), others later, because each searches text its own way (FTS5,
 * tsvector). Every method throws `std::runtime_error` on a database error.
 */
class Store {
 public:
  virtual ~Store() = default;

  /** Every file the index has read. */
  virtual std::vector<FileRow> files() = 0;
  /** Every unit's headers. */
  virtual std::vector<IncludeRow> includes() = 0;

  /** Starts a transaction; the writer runs one per batch. */
  virtual void begin() = 0;
  virtual void commit() = 0;
  /** Drops everything since begin(). */
  virtual void rollback() = 0;

  /**
   * Removes the file's symbols, definitions, relations and its own row, and
   * the includes whose unit it is.
   */
  virtual void forgetFile(const std::string& path) = 0;
  /** Removes every Qt type and member, which are read again as a whole. */
  virtual void forgetQt() = 0;

  /** Inserts or replaces the file by its path. */
  virtual void put(const FileRow& row) = 0;
  /** Inserts or replaces the symbol by its USR. */
  virtual void put(const SymbolRow& row) = 0;
  virtual void put(const IncludeRow& row) = 0;
  virtual void put(const DefinitionRow& row) = 0;
  virtual void put(const RelationRow& row) = 0;
  virtual void put(const QtTypeRow& row) = 0;
  virtual void put(const QtMemberRow& row) = 0;

  /** Rebuilds the text search and records when the run ended. */
  virtual void finish() = 0;
};

}  // namespace codeindex

#endif  // CODEINDEX_STORE_H
