// SPDX-License-Identifier: BSD-3-Clause

#include <sqlite3.h>

#include <bit>
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "records.h"
#include "sqlitestore.h"
#include "store.h"

namespace {

using codeindex::DefinitionRow;
using codeindex::FileRow;
using codeindex::IncludeRow;
using codeindex::RelationRow;
using codeindex::SymbolRow;

/** A database path of its own per test, removed first. */
std::filesystem::path freshDb(const std::string& name) {
  const auto dir = std::filesystem::temp_directory_path() / "codeindex-tests";
  std::filesystem::create_directories(dir);
  const auto db = dir / (name + ".db");
  for (const auto* suffix : {"", "-wal", "-shm"}) {
    std::filesystem::remove(db.string() + suffix);
  }
  return db;
}

/** Runs `sql` straight on the file and returns each row's first column. */
std::vector<std::string> rawQuery(const std::filesystem::path& db,
                                  const std::string& sql) {
  sqlite3* handle = nullptr;
  if (sqlite3_open(db.c_str(), &handle) != SQLITE_OK) {
    throw std::runtime_error(sqlite3_errmsg(handle));
  }
  std::vector<std::string> rows;
  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(handle, sql.c_str(), -1, &stmt, nullptr) !=
      SQLITE_OK) {
    const std::string error = sqlite3_errmsg(handle);
    sqlite3_close(handle);
    throw std::runtime_error(error);
  }
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    // sqlite3_column_text hands UTF-8 back as unsigned char.
    const auto* text = std::bit_cast<const char*>(sqlite3_column_text(stmt, 0));
    rows.emplace_back(text != nullptr ? text : "");
  }
  sqlite3_finalize(stmt);
  sqlite3_close(handle);
  return rows;
}

FileRow file(const std::string& path, const std::string& hash) {
  return {.path = path, .hash = hash, .kind = "header"};
}

SymbolRow symbol(const std::string& usr, const std::string& path) {
  return {.usr = usr,
          .kind = "class",
          .name = usr,
          .qualified = usr,
          .file = path,
          .line = 1};
}

}  // namespace

TEST_CASE("put and read files", "[store]") {
  const auto db = freshDb("files");
  auto store = codeindex::openSqlite(db);
  store->put(file("src/a.h", "1"));
  store->put(file("src/b.h", "2"));
  REQUIRE(store->files().size() == 2);

  store->put(file("src/a.h", "3"));
  const auto files = store->files();
  REQUIRE(files.size() == 2);
  for (const auto& row : files) {
    if (row.path == "src/a.h") {
      REQUIRE(row.hash == "3");
    }
  }
}

TEST_CASE("forgetFile removes every row of the file", "[store]") {
  const auto db = freshDb("forget");
  auto store = codeindex::openSqlite(db);
  for (const std::string path : {"src/a.h", "src/b.h"}) {
    store->put(file(path, "1"));
    store->put(symbol("c:@S@" + path, path));
    store->put(DefinitionRow{.usr = "c:@S@" + path, .file = path, .line = 2});
    store->put(RelationRow{.from_usr = "c:@S@" + path,
                           .to_usr = "c:@S@QObject",
                           .to_name = "QObject",
                           .kind = "base",
                           .file = path,
                           .line = 3});
    store->put(IncludeRow{.tu = path, .header = "src/c.h"});
  }

  store->forgetFile("src/a.h");

  REQUIRE(store->files().size() == 1);
  REQUIRE(store->files().front().path == "src/b.h");
  REQUIRE(store->includes().size() == 1);
  REQUIRE(store->includes().front().tu == "src/b.h");
  store.reset();
  for (const auto* table : {"symbol", "definition", "relation"}) {
    INFO(table);
    REQUIRE(rawQuery(db, std::string("SELECT file FROM ") + table) ==
            std::vector<std::string>{"src/b.h"});
  }
}

TEST_CASE("fts finds a word of a brief", "[store]") {
  const auto db = freshDb("fts");
  auto store = codeindex::openSqlite(db);
  auto row = symbol("c:@S@Rotator", "src/rotator.h");
  row.qualified = "Rotator";
  row.brief = "Turns the screen sideways.";
  store->put(row);
  store->finish();
  store.reset();
  REQUIRE(rawQuery(db,
                   "SELECT qualified FROM symbol_fts WHERE symbol_fts MATCH "
                   "'sideways'") == std::vector<std::string>{"Rotator"});
}

TEST_CASE("schema version change starts over", "[store]") {
  const auto db = freshDb("schema");
  codeindex::openSqlite(db)->put(file("src/a.h", "1"));
  rawQuery(db, "UPDATE meta SET value = '0' WHERE key = 'schema_version'");
  REQUIRE(rawQuery(db, "SELECT value FROM meta WHERE key = 'schema_version'") ==
          std::vector<std::string>{"0"});

  auto store = codeindex::openSqlite(db);
  REQUIRE(store->files().empty());
}

TEST_CASE("rollback keeps nothing", "[store]") {
  const auto db = freshDb("rollback");
  auto store = codeindex::openSqlite(db);
  store->begin();
  store->put(file("src/a.h", "1"));
  store->rollback();
  REQUIRE(store->files().empty());
}
