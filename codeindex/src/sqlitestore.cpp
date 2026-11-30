// SPDX-License-Identifier: BSD-3-Clause

#include "sqlitestore.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <sqlgen.hpp>
#include <sqlgen/sqlite.hpp>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "records.h"
#include "store.h"

namespace codeindex {
namespace {

using sqlgen::Flatten;
using sqlgen::PrimaryKey;
using namespace sqlgen::literals;  // NOLINT(google-build-using-namespace)

// The tables, private to this file: the records stay plain structs. The ones
// keyed by a column spell their fields out; the rest flatten their record.

struct FileTable {
  static constexpr const char* tablename = "file";
  PrimaryKey<std::string> path;
  std::string hash;
  std::string kind;
  std::int64_t parse_ms;
  std::int64_t indexed_at;
};

struct SymbolTable {
  static constexpr const char* tablename = "symbol";
  PrimaryKey<std::string> usr;
  std::string kind;
  std::string name;
  std::string qualified;
  std::string signature;
  std::string access;
  std::string parent_usr;
  std::string file;
  int line;
  bool is_static;
  bool is_virtual;
  bool is_const;
  bool is_override;
  std::string brief;
  std::string doc;
};

struct IncludeTable {
  static constexpr const char* tablename = "include";
  Flatten<IncludeRow> row;
};

struct DefinitionTable {
  static constexpr const char* tablename = "definition";
  Flatten<DefinitionRow> row;
};

struct RelationTable {
  static constexpr const char* tablename = "relation";
  Flatten<RelationRow> row;
};

struct QtTypeTable {
  static constexpr const char* tablename = "qt_type";
  Flatten<QtTypeRow> row;
};

struct QtMemberTable {
  static constexpr const char* tablename = "qt_member";
  Flatten<QtMemberRow> row;
};

struct MetaTable {
  static constexpr const char* tablename = "meta";
  PrimaryKey<std::string> key;
  std::string value;
};

/** Every table the schema has, the text search's included, to drop them. */
constexpr std::string_view kTables[] = {"file",       "symbol",   "include",
                                        "definition", "relation", "qt_type",
                                        "qt_member",  "meta",     "symbol_fts"};

/** The text search (over the symbol table's rows) and the lookups' indexes. */
constexpr std::string_view kExtraSchema[] = {
    R"(CREATE VIRTUAL TABLE IF NOT EXISTS "symbol_fts" USING fts5(
         qualified, brief, doc, content='symbol', content_rowid='rowid'))",
    R"(CREATE INDEX IF NOT EXISTS "symbol_name" ON "symbol"("name"))",
    R"(CREATE INDEX IF NOT EXISTS "symbol_file" ON "symbol"("file"))",
    R"(CREATE INDEX IF NOT EXISTS "relation_to" ON "relation"("to_usr"))",
    R"(CREATE INDEX IF NOT EXISTS "relation_from" ON "relation"("from_usr"))",
    R"(CREATE INDEX IF NOT EXISTS "relation_file" ON "relation"("file"))",
};

/** Throws `std::runtime_error` with sqlgen's message when `result` failed. */
template <class Result>
void check(const Result& result, std::string_view what) {
  if (!result) {
    throw std::runtime_error(
        std::format("sqlite: {}: {}", what, result.error().what()));
  }
}

/** The value of a successful `result`, or the throw of check(). */
template <class Result>
auto take(Result&& result, std::string_view what) {
  check(result, what);
  return std::forward<Result>(result).value();
}

std::int64_t unixNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

class SqliteStore final : public Store {
 public:
  explicit SqliteStore(sqlgen::Ref<sqlgen::sqlite::Connection> conn)
      : conn_(std::move(conn)) {}

  /** Creates what is missing, after dropping all of it on a version change. */
  void prepareSchema() {
    // Readers (docmcp) keep reading while the writer writes.
    exec("PRAGMA journal_mode=WAL");
    create<MetaTable>();
    const auto version =
        take((sqlgen::read<std::vector<MetaTable>> |
              sqlgen::where("key"_c == "schema_version"))(conn_),
             "read the schema version");
    const auto current = std::to_string(kSchemaVersion);
    if (!version.empty() && version.front().value != current) {
      for (const auto table : kTables) {
        exec(std::format(R"(DROP TABLE IF EXISTS "{}")", table));
      }
      create<MetaTable>();
    }
    create<FileTable>();
    create<SymbolTable>();
    create<IncludeTable>();
    create<DefinitionTable>();
    create<RelationTable>();
    create<QtTypeTable>();
    create<QtMemberTable>();
    for (const auto sql : kExtraSchema) {
      exec(std::string(sql));
    }
    check(sqlgen::insert_or_replace(
              conn_, MetaTable{.key = "schema_version", .value = current}),
          "write the schema version");
  }

  std::vector<FileRow> files() override {
    std::vector<FileRow> rows;
    for (auto& table :
         take(sqlgen::read<std::vector<FileTable>>(conn_), "read files")) {
      rows.push_back({.path = std::move(table.path.value()),
                      .hash = std::move(table.hash),
                      .kind = std::move(table.kind),
                      .parse_ms = table.parse_ms,
                      .indexed_at = table.indexed_at});
    }
    return rows;
  }

  std::vector<IncludeRow> includes() override {
    std::vector<IncludeRow> rows;
    for (auto& table : take(sqlgen::read<std::vector<IncludeTable>>(conn_),
                            "read includes")) {
      rows.push_back(std::move(table.row.get()));
    }
    return rows;
  }

  void begin() override { check(conn_->begin_transaction(), "begin"); }
  void commit() override { check(conn_->commit(), "commit"); }
  void rollback() override { check(conn_->rollback(), "rollback"); }

  void forgetFile(const std::string& path) override {
    check((sqlgen::delete_from<SymbolTable> |
           sqlgen::where("file"_c == path))(conn_),
          "forget symbols");
    check((sqlgen::delete_from<DefinitionTable> |
           sqlgen::where("file"_c == path))(conn_),
          "forget definitions");
    check((sqlgen::delete_from<RelationTable> |
           sqlgen::where("file"_c == path))(conn_),
          "forget relations");
    check((sqlgen::delete_from<IncludeTable> |
           sqlgen::where("tu"_c == path))(conn_),
          "forget includes");
    check((sqlgen::delete_from<FileTable> |
           sqlgen::where("path"_c == path))(conn_),
          "forget the file");
  }

  void forgetQt() override {
    check(sqlgen::delete_from<QtTypeTable>(conn_), "forget Qt types");
    check(sqlgen::delete_from<QtMemberTable>(conn_), "forget Qt members");
  }

  void put(const FileRow& row) override {
    check(sqlgen::insert_or_replace(conn_,
                                    FileTable{.path = row.path,
                                              .hash = row.hash,
                                              .kind = row.kind,
                                              .parse_ms = row.parse_ms,
                                              .indexed_at = row.indexed_at}),
          "put a file");
  }

  void put(const SymbolRow& row) override {
    check(sqlgen::insert_or_replace(conn_,
                                    SymbolTable{.usr = row.usr,
                                                .kind = row.kind,
                                                .name = row.name,
                                                .qualified = row.qualified,
                                                .signature = row.signature,
                                                .access = row.access,
                                                .parent_usr = row.parent_usr,
                                                .file = row.file,
                                                .line = row.line,
                                                .is_static = row.is_static,
                                                .is_virtual = row.is_virtual,
                                                .is_const = row.is_const,
                                                .is_override = row.is_override,
                                                .brief = row.brief,
                                                .doc = row.doc}),
          "put a symbol");
  }

  void put(const IncludeRow& row) override {
    check(sqlgen::insert(conn_, IncludeTable{.row = row}), "put an include");
  }
  void put(const DefinitionRow& row) override {
    check(sqlgen::insert(conn_, DefinitionTable{.row = row}),
          "put a definition");
  }
  void put(const RelationRow& row) override {
    check(sqlgen::insert(conn_, RelationTable{.row = row}), "put a relation");
  }
  void put(const QtTypeRow& row) override {
    check(sqlgen::insert(conn_, QtTypeTable{.row = row}), "put a Qt type");
  }
  void put(const QtMemberRow& row) override {
    check(sqlgen::insert(conn_, QtMemberTable{.row = row}), "put a Qt member");
  }

  void finish() override {
    exec(R"(INSERT INTO "symbol_fts"("symbol_fts") VALUES('rebuild'))");
    check(sqlgen::insert_or_replace(
              conn_, MetaTable{.key = "indexed_at",
                               .value = std::to_string(unixNow())}),
          "write indexed_at");
  }

 private:
  template <class Table>
  void create() {
    check((sqlgen::create_table<Table> | sqlgen::if_not_exists)(conn_),
          Table::tablename);
  }

  void exec(const std::string& sql) { check(conn_->execute(sql), sql); }

  sqlgen::Ref<sqlgen::sqlite::Connection> conn_;
};

}  // namespace

std::unique_ptr<Store> openSqlite(const std::filesystem::path& db) {
  if (db.has_parent_path()) {
    std::filesystem::create_directories(db.parent_path());
  }
  auto store = std::make_unique<SqliteStore>(
      take(sqlgen::sqlite::connect(db.string()), "open " + db.string()));
  store->prepareSchema();
  return store;
}

}  // namespace codeindex
