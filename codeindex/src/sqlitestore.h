// SPDX-License-Identifier: BSD-3-Clause

#ifndef CODEINDEX_SQLITESTORE_H
#define CODEINDEX_SQLITESTORE_H

#include <filesystem>
#include <memory>

#include "store.h"

namespace codeindex {

/** The schema's version; a database written with another starts over. */
constexpr int kSchemaVersion = 1;

/**
 * Opens (or creates, with its folder) the SQLite database at `db` as a
 * Store. The symbols' text search is an FTS5 table over them, `symbol_fts`.
 * A database whose `meta.schema_version` is not kSchemaVersion loses every
 * table first. Errors throw `std::runtime_error` with sqlgen's message.
 */
std::unique_ptr<Store> openSqlite(const std::filesystem::path& db);

}  // namespace codeindex

#endif  // CODEINDEX_SQLITESTORE_H
