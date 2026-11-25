// SPDX-License-Identifier: BSD-3-Clause

#include "mediadb.h"

#include <sqlite3.h>

#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>
#include <QStandardPaths>
#include <QtLogging>

namespace {

MediaDb* current = nullptr;

// The schema, version 1 (PRAGMA user_version; a later one migrates from
// it). files: what each file says, for the drawer's sort (ms since 1970),
// read again from the file whenever needed. media, tags and media_tags: the
// posts' tags (the Image Board Helper's downloads, a later step; empty until
// then), tied to a medium's id, not to its path (the user's call): its path
// now (none while it is lost), its origin (a site's post, "rule34.xxx/123")
// and a fingerprint of its content (size and a hash of its start), by which
// a walk finds a file moved or renamed outside the app and gives it its
// path again. A tag has a type (artist, character, copyright, general,
// meta; "" when the site gives none).
constexpr char kSchema[] =
    "PRAGMA journal_mode = WAL;"
    "PRAGMA synchronous = NORMAL;"
    "PRAGMA foreign_keys = ON;"
    "CREATE TABLE IF NOT EXISTS files ("
    "  path TEXT PRIMARY KEY,"
    "  folder TEXT NOT NULL,"
    "  size INTEGER NOT NULL,"
    "  modified INTEGER NOT NULL"
    ") WITHOUT ROWID;"
    "CREATE TABLE IF NOT EXISTS media ("
    "  id INTEGER PRIMARY KEY,"
    "  path TEXT UNIQUE,"
    "  origin TEXT UNIQUE,"
    "  fingerprint TEXT"
    ");"
    "CREATE INDEX IF NOT EXISTS media_by_fingerprint ON media (fingerprint);"
    "CREATE TABLE IF NOT EXISTS tags ("
    "  id INTEGER PRIMARY KEY,"
    "  name TEXT NOT NULL,"
    "  type TEXT NOT NULL DEFAULT '',"
    "  UNIQUE (name, type)"
    ");"
    "CREATE TABLE IF NOT EXISTS media_tags ("
    "  media INTEGER NOT NULL REFERENCES media (id) ON DELETE CASCADE,"
    "  tag INTEGER NOT NULL REFERENCES tags (id) ON DELETE CASCADE,"
    "  PRIMARY KEY (media, tag)"
    ") WITHOUT ROWID;"
    "CREATE INDEX IF NOT EXISTS media_tags_by_tag ON media_tags (tag);"
    "PRAGMA user_version = 1;";

// A prepared statement, finalized when it goes.
class Statement {
 public:
  Statement(sqlite3* db, const char* sql) {
    sqlite3_prepare_v2(db, sql, -1, &statement_, nullptr);
  }
  ~Statement() { sqlite3_finalize(statement_); }
  Statement(const Statement&) = delete;
  Statement& operator=(const Statement&) = delete;

  sqlite3_stmt* get() const { return statement_; }
  explicit operator bool() const { return statement_ != nullptr; }

  void bind(int column, const QString& text) {
    const QByteArray utf8 = text.toUtf8();
    sqlite3_bind_text(statement_, column, utf8.constData(),
                      static_cast<int>(utf8.size()), SQLITE_TRANSIENT);
  }
  void bind(int column, qint64 number) {
    sqlite3_bind_int64(statement_, column, number);
  }

  QString text(int column) const {
    // The column's bytes, UTF-8 text: sqlite3_column_blob gives them as
    // void*, which converts without a reinterpret_cast.
    const void* bytes = sqlite3_column_blob(statement_, column);
    return QString::fromUtf8(static_cast<const char*>(bytes),
                             sqlite3_column_bytes(statement_, column));
  }

 private:
  sqlite3_stmt* statement_ = nullptr;
};

}  // namespace

MediaDb::MediaDb(const QString& path) {
  QDir().mkpath(QFileInfo(path).absolutePath());
  sqlite3* db = nullptr;
  // FULLMUTEX: SQLite's own lock too, behind ours.
  if (sqlite3_open_v2(
          path.toUtf8().constData(), &db,
          SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
          nullptr) != SQLITE_OK) {
    qWarning("media.db: %s", sqlite3_errmsg(db));
    sqlite3_close(db);
  } else if (char* error = nullptr;
             sqlite3_exec(db, kSchema, nullptr, nullptr, &error) != SQLITE_OK) {
    qWarning("media.db: %s", error);
    sqlite3_free(error);
    sqlite3_close(db);
  } else {
    db_ = db;
  }
  current = this;
}

MediaDb::~MediaDb() {
  if (current == this) current = nullptr;
  sqlite3_close(db_);
}

MediaDb* MediaDb::instance() { return current; }

QString MediaDb::defaultPath() {
  return QStandardPaths::writableLocation(
             QStandardPaths::AppLocalDataLocation) +
         QLatin1String("/media.db");
}

bool MediaDb::isOpen() const { return db_ != nullptr; }

std::optional<FileFacts> MediaDb::file(const QString& path) const {
  const QMutexLocker lock(&mutex_);
  if (!db_) return std::nullopt;
  Statement query(db_,
                  "SELECT folder, size, modified FROM files WHERE path = ?");
  if (!query) return std::nullopt;
  query.bind(1, path);
  if (sqlite3_step(query.get()) != SQLITE_ROW) return std::nullopt;
  FileFacts facts;
  facts.folder = query.text(0);
  facts.size = sqlite3_column_int64(query.get(), 1);
  facts.modified = sqlite3_column_int64(query.get(), 2);
  return facts;
}

FileFacts MediaDb::factsOf(const QUrl& source) {
  if (const MediaDb* db = instance(); db && source.isLocalFile()) {
    if (std::optional<FileFacts> kept = db->file(source.toLocalFile())) {
      return *kept;
    }
  }
  return fileFacts(source);
}

bool MediaDb::putPost(const KeptPost&) { return false; }

std::optional<MediaDb::KeptPost> MediaDb::postByUrl(const QUrl&) const {
  return std::nullopt;
}

std::optional<MediaDb::KeptPost> MediaDb::postOfFile(const QString&) const {
  return std::nullopt;
}

void MediaDb::movePath(const QString&, const QString&) {}

void MediaDb::putFiles(const QList<KeptFile>& files) {
  if (files.isEmpty()) return;
  const QMutexLocker lock(&mutex_);
  if (!db_) return;
  sqlite3_exec(db_, "BEGIN", nullptr, nullptr, nullptr);
  Statement insert(db_,
                   "INSERT OR REPLACE INTO files (path, folder, size, modified)"
                   " VALUES (?, ?, ?, ?)");
  for (const KeptFile& file : files) {
    if (!insert) break;
    insert.bind(1, file.path);
    insert.bind(2, file.facts.folder);
    insert.bind(3, file.facts.size);
    insert.bind(4, file.facts.modified);
    sqlite3_step(insert.get());
    sqlite3_reset(insert.get());
  }
  sqlite3_exec(db_, "COMMIT", nullptr, nullptr, nullptr);
}
