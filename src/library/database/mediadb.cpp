// SPDX-License-Identifier: BSD-3-Clause

#include "mediadb.h"

#include <sqlite3.h>

#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>
#include <QStandardPaths>
#include <QUrlQuery>
#include <QtLogging>
#include <array>
#include <utility>

namespace owl::library::database {

namespace {

MediaDb* current = nullptr;

/**
 * The schema, version 1 (PRAGMA user_version; a later one migrates from
 * it). files: what each file says, for the drawer's sort (ms since 1970),
 * read again from the file whenever needed. media, tags and media_tags: the
 * posts' tags (the Image Board Helper's downloads, a later step; empty until
 * then), tied to a medium's id, not to its path (the user's call): its path
 * now (none while it is lost), its origin (a site's post, "rule34.xxx/123")
 * and a fingerprint of its content (size and a hash of its start), by which
 * a walk finds a file moved or renamed outside the app and gives it its
 * path again. A tag has a type (artist, character, copyright, general,
 * meta; "" when the site gives none).
 */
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
    "CREATE INDEX IF NOT EXISTS media_tags_by_tag ON media_tags (tag);";

/**
 * Version 1 to 2 (2026-11-25, the image boards' posts, Hydrus-style): each
 * medium's SHA-256 (of the file as it came) and the board's md5, and its
 * URLs: the post's page, where the board says it came from, the file's own
 * link. Only adds, so a version 1 database keeps all it had.
 */
constexpr char kSchema2[] =
    "BEGIN;"
    "ALTER TABLE media ADD COLUMN sha256 TEXT;"
    "ALTER TABLE media ADD COLUMN md5 TEXT;"
    "CREATE INDEX IF NOT EXISTS media_by_sha256 ON media (sha256);"
    "CREATE TABLE IF NOT EXISTS media_urls ("
    "  media INTEGER NOT NULL REFERENCES media (id) ON DELETE CASCADE,"
    "  url TEXT NOT NULL,"
    "  kind TEXT NOT NULL,"
    "  PRIMARY KEY (media, url)"
    ") WITHOUT ROWID;"
    "PRAGMA user_version = 2;"
    "COMMIT;";

/** A prepared statement, finalized when it goes. */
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

/**
 * Version 2 to 3 (2026-12-08, the search by title and tags,
 * docs/superpowers/specs/2026-12-08-pesquisa-por-tags-design.md). media:
 * the title the app shows (the file's name) and its kind (image, gif,
 * animated, video, audio, for the search's filter). tags.uses: how many
 * media have the tag, the suggestions' count, kept by triggers on
 * media_tags (a cascade's delete fires them too) so no letter typed counts
 * the whole table. files.tags_read: the file's modified when the tags
 * inside it were read (null: never), so the import reads a file again only
 * when it changed. Two FTS5 indexes, of external content, kept by
 * triggers: media_title_fts, trigram, finds a piece of a title anywhere;
 * tag_name_fts finds a tag by its name or a prefix of it (blu*), the ASCII
 * punctuation the boards use in names (blue_eyes, dy.jpeg_(artist)) part
 * of a term. Built from the rows there already, then rebuilt.
 */
constexpr char kSchema3[] =
    "BEGIN;"
    "ALTER TABLE media ADD COLUMN title TEXT;"
    "ALTER TABLE media ADD COLUMN kind TEXT;"
    "ALTER TABLE tags ADD COLUMN uses INTEGER NOT NULL DEFAULT 0;"
    "ALTER TABLE files ADD COLUMN tags_read INTEGER;"
    "CREATE TRIGGER tag_used AFTER INSERT ON media_tags BEGIN"
    "  UPDATE tags SET uses = uses + 1 WHERE id = new.tag;"
    " END;"
    "CREATE TRIGGER tag_unused AFTER DELETE ON media_tags BEGIN"
    "  UPDATE tags SET uses = uses - 1 WHERE id = old.tag;"
    " END;"
    "UPDATE tags SET uses ="
    " (SELECT COUNT(*) FROM media_tags WHERE tag = tags.id);"
    "CREATE VIRTUAL TABLE media_title_fts USING fts5(title,"
    " content='media', content_rowid='id', tokenize='trigram');"
    "CREATE TRIGGER media_title_added AFTER INSERT ON media BEGIN"
    "  INSERT INTO media_title_fts (rowid, title) VALUES (new.id, new.title);"
    " END;"
    "CREATE TRIGGER media_title_gone AFTER DELETE ON media BEGIN"
    "  INSERT INTO media_title_fts (media_title_fts, rowid, title)"
    "  VALUES ('delete', old.id, old.title);"
    " END;"
    "CREATE TRIGGER media_title_changed AFTER UPDATE OF title ON media BEGIN"
    "  INSERT INTO media_title_fts (media_title_fts, rowid, title)"
    "  VALUES ('delete', old.id, old.title);"
    "  INSERT INTO media_title_fts (rowid, title) VALUES (new.id, new.title);"
    " END;"
    "CREATE VIRTUAL TABLE tag_name_fts USING fts5(name,"
    " content='tags', content_rowid='id',"
    " tokenize=\"unicode61 tokenchars '_-.:()!?''&+/'\", prefix='2 3');"
    "CREATE TRIGGER tag_name_added AFTER INSERT ON tags BEGIN"
    "  INSERT INTO tag_name_fts (rowid, name) VALUES (new.id, new.name);"
    " END;"
    "CREATE TRIGGER tag_name_gone AFTER DELETE ON tags BEGIN"
    "  INSERT INTO tag_name_fts (tag_name_fts, rowid, name)"
    "  VALUES ('delete', old.id, old.name);"
    " END;"
    "CREATE TRIGGER tag_name_changed AFTER UPDATE OF name ON tags BEGIN"
    "  INSERT INTO tag_name_fts (tag_name_fts, rowid, name)"
    "  VALUES ('delete', old.id, old.name);"
    "  INSERT INTO tag_name_fts (rowid, name) VALUES (new.id, new.name);"
    " END;"
    "INSERT INTO media_title_fts (media_title_fts) VALUES ('rebuild');"
    "INSERT INTO tag_name_fts (tag_name_fts) VALUES ('rebuild');"
    "PRAGMA user_version = 3;"
    "COMMIT;";

/** The schema's version, by PRAGMA user_version. */
int versionOf(sqlite3* db) {
  Statement query(db, "PRAGMA user_version");
  return query && sqlite3_step(query.get()) == SQLITE_ROW
             ? sqlite3_column_int(query.get(), 0)
             : 0;
}

/** Each migration, by the version it brings the schema to, in order. */
struct Migration {
  int version;
  const char* sql;
};
constexpr std::array kMigrations = {Migration{2, kSchema2},
                                    Migration{3, kSchema3}};

/**
 * Brings db's schema to the latest version, one version at a time (each
 * its own transaction); false if one failed.
 */
bool migrate(sqlite3* db) {
  for (const Migration& step : kMigrations) {
    if (versionOf(db) >= step.version) continue;
    char* error = nullptr;
    if (sqlite3_exec(db, step.sql, nullptr, nullptr, &error) != SQLITE_OK) {
      qWarning("media.db: version %d: %s", step.version, error);
      sqlite3_free(error);
      sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr);
      return false;
    }
  }
  return true;
}

constexpr char kPostUrl[] = "post";
constexpr char kSourceUrl[] = "source";
constexpr char kFileUrl[] = "file";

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
  } else if (!migrate(db)) {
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

std::optional<owl::library::FileFacts> MediaDb::file(
    const QString& path) const {
  const QMutexLocker lock(&mutex_);
  if (!db_) return std::nullopt;
  Statement query(db_,
                  "SELECT folder, size, modified FROM files WHERE path = ?");
  if (!query) return std::nullopt;
  query.bind(1, path);
  if (sqlite3_step(query.get()) != SQLITE_ROW) return std::nullopt;
  owl::library::FileFacts facts;
  facts.folder = query.text(0);
  facts.size = sqlite3_column_int64(query.get(), 1);
  facts.modified = sqlite3_column_int64(query.get(), 2);
  return facts;
}

owl::library::FileFacts MediaDb::factsOf(const QUrl& source) {
  if (const MediaDb* db = instance(); db && source.isLocalFile()) {
    if (std::optional<owl::library::FileFacts> kept =
            db->file(source.toLocalFile())) {
      return *kept;
    }
  }
  return owl::library::fileFacts(source);
}

bool MediaDb::putPost(const KeptPost& post) {
  const QString origin = post.info.post.toString(QUrl::FullyEncoded);
  if (origin.isEmpty()) return false;
  const QMutexLocker lock(&mutex_);
  if (!db_) return false;
  sqlite3_exec(db_, "BEGIN", nullptr, nullptr, nullptr);
  bool ok = true;
  const auto run = [&ok](Statement& statement) {
    ok = ok && statement && sqlite3_step(statement.get()) == SQLITE_DONE;
    sqlite3_reset(statement.get());
  };
  // Another medium at this path lost its file to this one.
  Statement free_path(db_,
                      "UPDATE media SET path = NULL WHERE path = ?"
                      " AND origin IS NOT ?");
  free_path.bind(1, post.path);
  free_path.bind(2, origin);
  run(free_path);
  Statement upsert(db_,
                   "INSERT INTO media (path, origin, sha256, md5)"
                   " VALUES (?, ?, ?, ?) ON CONFLICT (origin) DO UPDATE SET"
                   " path = excluded.path, sha256 = excluded.sha256,"
                   " md5 = excluded.md5 RETURNING id");
  qint64 media = 0;
  if (ok && upsert) {
    upsert.bind(1, post.path);
    upsert.bind(2, origin);
    upsert.bind(3, post.sha256);
    upsert.bind(4, post.info.md5);
    if (sqlite3_step(upsert.get()) == SQLITE_ROW) {
      media = sqlite3_column_int64(upsert.get(), 0);
    }
    sqlite3_reset(upsert.get());
  }
  ok = ok && media > 0;
  for (const char* sql : {"DELETE FROM media_tags WHERE media = ?",
                          "DELETE FROM media_urls WHERE media = ?"}) {
    Statement clear(db_, sql);
    clear.bind(1, media);
    run(clear);
  }
  Statement tag(db_, "INSERT OR IGNORE INTO tags (name, type) VALUES (?, ?)");
  Statement link(db_,
                 "INSERT OR IGNORE INTO media_tags (media, tag) SELECT ?, id"
                 " FROM tags WHERE name = ? AND type = ?");
  for (const owl::library::post::PostTag& each : post.info.tags) {
    tag.bind(1, each.name);
    tag.bind(2, each.ns);
    run(tag);
    link.bind(1, media);
    link.bind(2, each.name);
    link.bind(3, each.ns);
    run(link);
  }
  Statement url(db_,
                "INSERT OR IGNORE INTO media_urls (media, url, kind)"
                " VALUES (?, ?, ?)");
  for (const auto& [link_url, kind] : {std::pair{post.info.post, kPostUrl},
                                       std::pair{post.info.source, kSourceUrl},
                                       std::pair{post.info.file, kFileUrl}}) {
    if (link_url.isEmpty()) continue;
    url.bind(1, media);
    url.bind(2, link_url.toString(QUrl::FullyEncoded));
    url.bind(3, QString::fromLatin1(kind));
    run(url);
  }
  sqlite3_exec(db_, ok ? "COMMIT" : "ROLLBACK", nullptr, nullptr, nullptr);
  return ok;
}

std::optional<MediaDb::KeptPost> MediaDb::postWhere(
    const char* column, const QString& value) const {
  const QMutexLocker lock(&mutex_);
  if (!db_) return std::nullopt;
  const QByteArray sql =
      QByteArray("SELECT id, path, origin, sha256, md5 FROM media WHERE ") +
      column + " = ?";
  Statement medium(db_, sql.constData());
  if (!medium) return std::nullopt;
  medium.bind(1, value);
  if (sqlite3_step(medium.get()) != SQLITE_ROW) return std::nullopt;
  const qint64 id = sqlite3_column_int64(medium.get(), 0);
  KeptPost post;
  post.path = medium.text(1);
  post.info.post = QUrl(medium.text(2), QUrl::StrictMode);
  post.sha256 = medium.text(3);
  post.info.md5 = medium.text(4);
  // The site and the id, from the post's page (host, id=).
  post.info.site = post.info.post.host();
  post.info.id = QUrlQuery(post.info.post).queryItemValue(QStringLiteral("id"));
  Statement tags(db_,
                 "SELECT tags.name, tags.type FROM media_tags JOIN tags"
                 " ON tags.id = media_tags.tag WHERE media_tags.media = ?");
  tags.bind(1, id);
  while (tags && sqlite3_step(tags.get()) == SQLITE_ROW) {
    post.info.tags.append(
        owl::library::post::PostTag{tags.text(1), tags.text(0)});
  }
  Statement urls(db_, "SELECT url, kind FROM media_urls WHERE media = ?");
  urls.bind(1, id);
  while (urls && sqlite3_step(urls.get()) == SQLITE_ROW) {
    const QString kind = urls.text(1);
    const QUrl link(urls.text(0), QUrl::StrictMode);
    if (kind == QLatin1String(kSourceUrl)) post.info.source = link;
    if (kind == QLatin1String(kFileUrl)) post.info.file = link;
  }
  return post;
}

std::optional<MediaDb::KeptPost> MediaDb::postByUrl(const QUrl& post) const {
  return postWhere("origin", post.toString(QUrl::FullyEncoded));
}

std::optional<MediaDb::KeptPost> MediaDb::postOfFile(
    const QString& path) const {
  return postWhere("path", path);
}

void MediaDb::movePath(const QString& from, const QString& to) {
  const QMutexLocker lock(&mutex_);
  if (!db_) return;
  Statement move(db_, "UPDATE media SET path = ? WHERE path = ?");
  if (!move) return;
  move.bind(1, to);
  move.bind(2, from);
  sqlite3_step(move.get());
}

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

}  // namespace owl::library::database
