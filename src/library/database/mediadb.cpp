// SPDX-License-Identifier: BSD-3-Clause

#include "mediadb.h"

#include <owl/external/qt/async/thread.h>
#include <sqlite3.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QStandardPaths>
#include <QThreadPool>
#include <QUrlQuery>
#include <QtLogging>
#include <array>
#include <utility>

#include "applogcalls.h"
#include "mediakind.h"
#include "sqlrow.h"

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

/**
 * Version 4 (the tags window, 2026-12-10): the tags' stamp, one row that
 * the triggers move at each tag a medium gets or loses, so the tags' cache
 * (tags.bin) knows whether it is the database's.
 */
constexpr char kSchema4[] =
    "BEGIN;"
    "CREATE TABLE tag_stamp (n INTEGER NOT NULL);"
    "INSERT INTO tag_stamp (n) VALUES (0);"
    "CREATE TRIGGER tag_stamp_used AFTER INSERT ON media_tags BEGIN"
    "  UPDATE tag_stamp SET n = n + 1;"
    " END;"
    "CREATE TRIGGER tag_stamp_unused AFTER DELETE ON media_tags BEGIN"
    "  UPDATE tag_stamp SET n = n + 1;"
    " END;"
    "PRAGMA user_version = 4;"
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
constexpr std::array kMigrations = {
    Migration{2, kSchema2}, Migration{3, kSchema3}, Migration{4, kSchema4}};

/**
 * Brings db's schema to the latest version, one version at a time (each
 * its own transaction); false if one failed.
 */
bool migrate(sqlite3* db) {
  for (const Migration& step : kMigrations) {
    if (versionOf(db) >= step.version) continue;
    char* error = nullptr;
    if (sqlite3_exec(db, step.sql, nullptr, nullptr, &error) != SQLITE_OK) {
      owl::core::applog::warning(owl::core::applog::kLibrary,
                                 "media.db: version {}: {}", step.version,
                                 error);
      sqlite3_free(error);
      sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr);
      return false;
    }
  }
  return true;
}

/** text as one FTS5 string: in double quotes, its own doubled. */
QString ftsString(const QString& text) {
  QString quoted = text;
  quoted.replace(QLatin1Char('"'), QLatin1String("\"\""));
  return QLatin1Char('"') + quoted + QLatin1Char('"');
}

/** text for LIKE with a backslash ESCAPE: its %, _ and backslashes as such. */
QString likeText(const QString& text) {
  QString escaped;
  for (const QChar letter : text) {
    if (letter == u'%' || letter == u'_' || letter == u'\\') {
      escaped += QLatin1Char('\\');
    }
    escaped += letter;
  }
  return escaped;
}

/** The fewest letters the trigram indexes. */
constexpr qsizetype kTrigram = 3;
/** The most values bound in one statement's IN (...). */
constexpr qsizetype kBatch = 500;

/**
 * The SQL of the ids of the tags term names (its namespace too, when it
 * has one), with its values in order.
 */
QString tagIdsOf(const owl::library::search::Term& term, QStringList* values) {
  QString sql;
  if (term.prefix) {
    // FTS5 finds them by the index; LIKE keeps the names that start so (a
    // name the tokenizer splits matches inside too).
    sql = QStringLiteral(
        "SELECT id FROM tags WHERE id IN (SELECT rowid FROM tag_name_fts"
        " WHERE tag_name_fts MATCH ?) AND name LIKE ? ESCAPE '\\'");
    values->append(QLatin1String("name : ") + ftsString(term.name) +
                   QLatin1Char('*'));
    values->append(likeText(term.name) + QLatin1Char('%'));
  } else {
    sql = QStringLiteral("SELECT id FROM tags WHERE name = ?");
    values->append(term.name);
  }
  if (!term.ns.isEmpty()) {
    sql += QLatin1String(" AND type = ?");
    values->append(term.ns);
  }
  return sql;
}

constexpr char kPostUrl[] = "post";
constexpr char kSourceUrl[] = "source";
constexpr char kFileUrl[] = "file";

/**
 * The database at path, with the current schema; null when it can't be
 * opened or migrated (said in the log).
 */
sqlite3* openAt(const QString& path) {
  sqlite3* db = nullptr;
  // FULLMUTEX: SQLite's own lock too, behind ours.
  if (sqlite3_open_v2(
          path.toUtf8().constData(), &db,
          SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
          nullptr) != SQLITE_OK) {
    owl::core::applog::warning(owl::core::applog::kLibrary, "media.db: {}",
                               sqlite3_errmsg(db));
    sqlite3_close(db);
    return nullptr;
  }
  if (char* error = nullptr;
      sqlite3_exec(db, kSchema, nullptr, nullptr, &error) != SQLITE_OK) {
    owl::core::applog::warning(owl::core::applog::kLibrary, "media.db: {}",
                               error);
    sqlite3_free(error);
    sqlite3_close(db);
    return nullptr;
  }
  if (!migrate(db)) {
    sqlite3_close(db);
    return nullptr;
  }
  return db;
}

}  // namespace

MediaDb::MediaDb(const QString& path) : path_(path) {
  // One writer: the moves go in the order they were asked.
  writer_.setMaxThreadCount(1);
  QDir().mkpath(QFileInfo(path).absolutePath());
  db_ = openAt(path);
  current = this;
}

MediaDb::~MediaDb() {
  if (current == this) current = nullptr;
  // A move moveLater() queued still writes, before the connection goes.
  writer_.waitForDone();
  sqlite3_close(db_);
}

MediaDb* MediaDb::instance() { return current; }

QString MediaDb::defaultPath() {
  return QStandardPaths::writableLocation(
             QStandardPaths::AppLocalDataLocation) +
         QLatin1String("/media.db");
}

bool MediaDb::isOpen() const {
  const QMutexLocker lock(&mutex_);
  return db_ != nullptr;
}

bool MediaDb::reset() {
  // A move queued before still goes to the old database.
  writer_.waitForDone();
  const QMutexLocker lock(&mutex_);
  // Closing the last connection checkpoints its WAL into the file.
  sqlite3_close(db_);
  db_ = nullptr;
  const QString backup = path_ + QLatin1String(".bak");
  QFile::remove(backup);
  const bool renamed = QFile::rename(path_, backup);
  db_ = openAt(path_);
  owl::core::applog::info(owl::core::applog::kLibrary, "media.db: reset, {}",
                          renamed ? "old one kept as media.db.bak"
                                  : "rename failed, old one opened again");
  // The tags' cache is made again from the new one (the lock held, as after
  // every write of tags).
  if (tags_changed_) tags_changed_();
  return renamed && db_ != nullptr;
}

bool MediaDb::forgetFiles() {
  // A move queued before is of the files forgotten.
  writer_.waitForDone();
  const QMutexLocker lock(&mutex_);
  if (!db_) return false;
  const bool gone = sqlite3_exec(db_,
                                 "BEGIN;"
                                 "DELETE FROM files;"
                                 "DELETE FROM media WHERE origin IS NULL;"
                                 "COMMIT;",
                                 nullptr, nullptr, nullptr) == SQLITE_OK;
  if (!gone) {
    owl::core::applog::warning(owl::core::applog::kLibrary,
                               "media.db: forget the files: {}",
                               sqlite3_errmsg(db_));
    sqlite3_exec(db_, "ROLLBACK", nullptr, nullptr, nullptr);
  }
  if (tags_changed_) tags_changed_();
  return gone;
}

QString MediaDb::kindOf(const QString& file_name) {
  switch (owl::media::formats::mediaKindOf(file_name)) {
    case owl::media::formats::MediaKind::kVideo:
      return QStringLiteral("video");
    case owl::media::formats::MediaKind::kAudio:
      return QStringLiteral("audio");
    case owl::media::formats::MediaKind::kImage:
      return file_name.endsWith(QLatin1String(".gif"), Qt::CaseInsensitive)
                 ? QStringLiteral("gif")
                 : QStringLiteral("image");
    case owl::media::formats::MediaKind::kNone:
      break;
  }
  return {};
}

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
  // Read before the lock: a walk of its folder may come late, or never (a
  // folder the user chose), and the search finds only media with a file.
  const bool on_disk = QFileInfo(post.path).isFile();
  const owl::library::FileFacts facts =
      owl::library::fileFacts(QUrl::fromLocalFile(post.path));
  const QMutexLocker lock(&mutex_);
  if (!db_) return false;
  sqlite3_exec(db_, "BEGIN", nullptr, nullptr, nullptr);
  bool ok = true;
  const auto run = [&ok](Statement& statement) {
    ok = ok && statement && sqlite3_step(statement.get()) == SQLITE_DONE;
    sqlite3_reset(statement.get());
  };
  // The medium a walk made for this file (no origin) becomes the post's,
  // when the post has none yet.
  Statement adopt(
      db_,
      "UPDATE media SET origin = ?2 WHERE path = ?1 AND origin IS"
      " NULL AND NOT EXISTS (SELECT 1 FROM media WHERE origin = ?2)");
  adopt.bind(1, post.path);
  adopt.bind(2, origin);
  run(adopt);
  // Else it goes (the post's tags stand for it), and the tags inside the
  // file are read again.
  Statement walked(db_, "DELETE FROM media WHERE path = ? AND origin IS NULL");
  walked.bind(1, post.path);
  run(walked);
  if (sqlite3_changes(db_) > 0) {
    Statement unread(db_, "UPDATE files SET tags_read = NULL WHERE path = ?");
    unread.bind(1, post.path);
    run(unread);
  }
  // Another post at this path lost its file to this one.
  Statement free_path(db_,
                      "UPDATE media SET path = NULL WHERE path = ?"
                      " AND origin IS NOT ?");
  free_path.bind(1, post.path);
  free_path.bind(2, origin);
  run(free_path);
  Statement upsert(
      db_,
      "INSERT INTO media (path, origin, sha256, md5, title, kind)"
      " VALUES (?, ?, ?, ?, ?, ?) ON CONFLICT (origin) DO UPDATE SET"
      " path = excluded.path, sha256 = excluded.sha256, md5 = excluded.md5,"
      " title = excluded.title, kind = excluded.kind RETURNING id");
  qint64 media = 0;
  if (ok && upsert) {
    const QString name = QFileInfo(post.path).fileName();
    upsert.bind(1, post.path);
    upsert.bind(2, origin);
    upsert.bind(3, post.sha256);
    upsert.bind(4, post.info.md5);
    upsert.bind(5, name);
    upsert.bind(6, kindOf(name));
    if (sqlite3_step(upsert.get()) == SQLITE_ROW) {
      media = sqlite3_column_int64(upsert.get(), 0);
    }
    sqlite3_reset(upsert.get());
  }
  ok = ok && media > 0;
  if (on_disk) {
    // An upsert: tags_read stays (the tags inside the file are read once).
    Statement file(db_,
                   "INSERT INTO files (path, folder, size, modified)"
                   " VALUES (?, ?, ?, ?) ON CONFLICT (path) DO UPDATE SET"
                   " folder = excluded.folder, size = excluded.size,"
                   " modified = excluded.modified");
    file.bind(1, post.path);
    file.bind(2, facts.folder);
    file.bind(3, facts.size);
    file.bind(4, facts.modified);
    run(file);
  }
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
  if (ok && tags_changed_) tags_changed_();
  return ok;
}

std::optional<MediaDb::KeptPost> MediaDb::postWhere(
    const char* column, const QString& value) const {
  const QMutexLocker lock(&mutex_);
  if (!db_) return std::nullopt;
  const QByteArray sql =
      QByteArray("SELECT id, path, origin, sha256, md5 FROM media WHERE ") +
      column + " = ? AND origin IS NOT NULL";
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

std::optional<MediaDb::KeptPost> MediaDb::postByMd5(const QString& md5) const {
  if (md5.isEmpty()) return std::nullopt;
  return postWhere("lower(md5)", md5.toLower());
}

std::optional<MediaDb::KeptPost> MediaDb::postOfFile(
    const QString& path) const {
  return postWhere("path", path);
}

QSet<QString> MediaDb::postOrigins() const {
  QSet<QString> origins;
  const QMutexLocker lock(&mutex_);
  if (!db_) return origins;
  Statement rows(db_, "SELECT origin FROM media WHERE origin IS NOT NULL");
  if (!rows) return origins;
  while (sqlite3_step(rows.get()) == SQLITE_ROW) origins.insert(rows.text(0));
  return origins;
}

QSet<QString> MediaDb::postMd5s() const {
  QSet<QString> md5s;
  const QMutexLocker lock(&mutex_);
  if (!db_) return md5s;
  Statement rows(db_, "SELECT md5 FROM media WHERE md5 IS NOT NULL");
  if (!rows) return md5s;
  while (sqlite3_step(rows.get()) == SQLITE_ROW) {
    md5s.insert(rows.text(0).toLower());
  }
  return md5s;
}

void MediaDb::movePath(const QString& from, const QString& to) {
  if (from.isEmpty() || to.isEmpty() || from == to) return;
  // Read before the lock. A file's own name and kind change with it; what a
  // folder holds keeps its names.
  const QFileInfo target(to);
  const QString name = target.fileName();
  const owl::library::FileFacts facts =
      owl::library::fileFacts(QUrl::fromLocalFile(to));
  const QMutexLocker lock(&mutex_);
  if (!db_) return;
  sqlite3_exec(db_, "BEGIN", nullptr, nullptr, nullptr);
  // ?1 is from, ?2 to: the file itself or, a folder, what it holds (a
  // sibling whose name only starts the same isn't in it).
  constexpr const char* kUnder =
      " (path = ?1 OR substr(path, 1, length(?1) + 1) = ?1 || '/')";
  constexpr const char* kMoved = "?2 || substr(path, length(?1) + 1)";
  const auto run = [this, &from, &to](const QByteArray& sql, const auto& more) {
    Statement statement(db_, sql.constData());
    if (!statement) {
      owl::core::applog::warning(owl::core::applog::kLibrary,
                                 "media.db: move: {}", sqlite3_errmsg(db_));
      return;
    }
    statement.bind(1, from);
    statement.bind(2, to);
    more(statement);
    sqlite3_step(statement.get());
  };
  const auto none = [](Statement&) {};
  // A walk may have made media and files at the new paths already: the
  // moved ones take their places.
  run(QByteArray("DELETE FROM media WHERE origin IS NULL AND path IN"
                 " (SELECT ") +
          kMoved + " FROM media WHERE" + kUnder + ")",
      none);
  run(QByteArray("UPDATE media SET path = ") + kMoved +
          ", title = CASE WHEN path = ?1 THEN ?3 ELSE title END,"
          " kind = CASE WHEN path = ?1 THEN ?4 ELSE kind END WHERE" +
          kUnder,
      [&name](Statement& statement) {
        statement.bind(3, name);
        statement.bind(4, kindOf(name));
      });
  run(QByteArray("DELETE FROM files WHERE path IN (SELECT ") + kMoved +
          " FROM files WHERE" + kUnder + ")",
      none);
  run(QByteArray("UPDATE files SET path = ") + kMoved +
          ", folder = CASE WHEN path = ?1 THEN ?3 ELSE"
          " ?2 || substr(folder, length(?1) + 1) END WHERE" +
          kUnder,
      [&facts](Statement& statement) { statement.bind(3, facts.folder); });
  // A file the walks never saw (a download's) now has its facts, for the
  // search's join.
  if (target.isFile()) {
    run("INSERT INTO files (path, folder, size, modified) VALUES"
        " (?2, ?3, ?4, ?5) ON CONFLICT (path) DO UPDATE SET"
        " folder = excluded.folder, size = excluded.size,"
        " modified = excluded.modified",
        [&facts](Statement& statement) {
          statement.bind(3, facts.folder);
          statement.bind(4, facts.size);
          statement.bind(5, facts.modified);
        });
  }
  sqlite3_exec(db_, "COMMIT", nullptr, nullptr, nullptr);
}

void MediaDb::moveLater(const QString& from, const QString& to) {
  owl::external::qt::async::start(writer_, "database write",
                                  [this, from, to] { movePath(from, to); });
}

void MediaDb::putFiles(const QList<KeptFile>& files) {
  if (files.isEmpty()) return;
  const QMutexLocker lock(&mutex_);
  if (!db_) return;
  sqlite3_exec(db_, "BEGIN", nullptr, nullptr, nullptr);
  // An upsert, not a replace: tags_read stays.
  Statement insert(db_,
                   "INSERT INTO files (path, folder, size, modified)"
                   " VALUES (?, ?, ?, ?) ON CONFLICT (path) DO UPDATE SET"
                   " folder = excluded.folder, size = excluded.size,"
                   " modified = excluded.modified");
  // Rewritten only when it changed: each change rewrites the title's index.
  Statement medium(db_,
                   "INSERT INTO media (path, title, kind) VALUES (?, ?, ?)"
                   " ON CONFLICT (path) DO UPDATE SET title = excluded.title,"
                   " kind = excluded.kind WHERE title IS NOT excluded.title"
                   " OR kind IS NOT excluded.kind");
  for (const KeptFile& file : files) {
    if (!insert || !medium) break;
    insert.bind(1, file.path);
    insert.bind(2, file.facts.folder);
    insert.bind(3, file.facts.size);
    insert.bind(4, file.facts.modified);
    sqlite3_step(insert.get());
    sqlite3_reset(insert.get());
    const QString title =
        file.title.isEmpty() ? QFileInfo(file.path).fileName() : file.title;
    medium.bind(1, file.path);
    medium.bind(2, title);
    medium.bind(3, file.kind.isEmpty() ? kindOf(title) : file.kind);
    sqlite3_step(medium.get());
    sqlite3_reset(medium.get());
  }
  sqlite3_exec(db_, "COMMIT", nullptr, nullptr, nullptr);
}

bool MediaDb::putFileTags(const QString& path, qint64 modified,
                          const QList<owl::library::post::PostTag>& tags) {
  return putFileTags({FileTags{path, modified, tags}});
}

bool MediaDb::putFileTags(const QList<FileTags>& files) {
  if (files.isEmpty()) return true;
  const QMutexLocker lock(&mutex_);
  if (!db_) return false;
  sqlite3_exec(db_, "BEGIN", nullptr, nullptr, nullptr);
  bool ok = true;
  const auto run = [&ok](Statement& statement) {
    ok = ok && statement && sqlite3_step(statement.get()) == SQLITE_DONE;
    sqlite3_reset(statement.get());
  };
  // The file's medium: its post's, or one of its own.
  Statement medium(db_,
                   "INSERT INTO media (path, title, kind) VALUES (?, ?, ?)"
                   " ON CONFLICT (path) DO NOTHING");
  Statement tag(db_, "INSERT OR IGNORE INTO tags (name, type) VALUES (?, ?)");
  Statement link(db_,
                 "INSERT OR IGNORE INTO media_tags (media, tag) SELECT"
                 " media.id, tags.id FROM media, tags WHERE media.path = ?"
                 " AND tags.name = ? AND tags.type = ?");
  Statement read(db_, "UPDATE files SET tags_read = ? WHERE path = ?");
  for (const FileTags& file : files) {
    const QString name = QFileInfo(file.path).fileName();
    medium.bind(1, file.path);
    medium.bind(2, name);
    medium.bind(3, kindOf(name));
    run(medium);
    for (const owl::library::post::PostTag& each : file.tags) {
      tag.bind(1, each.name);
      tag.bind(2, each.ns);
      run(tag);
      link.bind(1, file.path);
      link.bind(2, each.name);
      link.bind(3, each.ns);
      run(link);
    }
    read.bind(1, file.modified);
    read.bind(2, file.path);
    run(read);
  }
  sqlite3_exec(db_, ok ? "COMMIT" : "ROLLBACK", nullptr, nullptr, nullptr);
  if (ok && tags_changed_) tags_changed_();
  return ok;
}

std::optional<qint64> MediaDb::tagsReadAt(const QString& path) const {
  const QMutexLocker lock(&mutex_);
  if (!db_) return std::nullopt;
  Statement query(db_, "SELECT tags_read FROM files WHERE path = ?");
  if (!query) return std::nullopt;
  query.bind(1, path);
  if (sqlite3_step(query.get()) != SQLITE_ROW ||
      sqlite3_column_type(query.get(), 0) == SQLITE_NULL) {
    return std::nullopt;
  }
  return sqlite3_column_int64(query.get(), 0);
}

QList<MediaDb::Candidate> MediaDb::candidates(
    const owl::library::search::SearchQuery& query, const QString& kind,
    int limit) const {
  // The positive terms: each one, plain or `~`.
  QList<owl::library::search::Term> terms = query.plain;
  terms += query.anyOf;
  if (terms.isEmpty() || limit <= 0) return {};
  // Each way a medium is hit, with whether it was by its title.
  QStringList hits;
  QStringList values;
  for (const owl::library::search::Term& term : std::as_const(terms)) {
    if (term.ns.isEmpty()) {
      if (term.name.size() >= kTrigram) {
        hits.append(QStringLiteral(
            "SELECT rowid, 1 FROM media_title_fts WHERE media_title_fts"
            " MATCH ?"));
        values.append(QLatin1String("title : ") + ftsString(term.name));
      } else {
        hits.append(QStringLiteral(
            "SELECT id, 1 FROM media WHERE title LIKE ? ESCAPE '\\'"));
        values.append(QLatin1Char('%') + likeText(term.name) +
                      QLatin1Char('%'));
      }
    }
    hits.append(
        QLatin1String("SELECT media, 0 FROM media_tags WHERE tag IN (") +
        tagIdsOf(term, &values) + QLatin1Char(')'));
  }
  QString sql = QLatin1String("WITH hit (id, title) AS (") +
                hits.join(QLatin1String(" UNION ALL ")) +
                QLatin1String(
                    ") SELECT media.id, media.path, media.title, media.kind,"
                    " files.modified, files.size, MAX(hit.title) FROM hit"
                    " JOIN media ON media.id = hit.id"
                    " JOIN files ON files.path = media.path WHERE 1");
  if (kind == QLatin1String("animated")) {
    sql += QLatin1String(" AND media.kind IN ('animated', 'gif', 'video')");
  } else if (!kind.isEmpty()) {
    sql += QLatin1String(" AND media.kind = ?");
    values.append(kind);
  }
  for (const owl::library::search::Term& term : query.excluded) {
    sql += QLatin1String(
               " AND NOT EXISTS (SELECT 1 FROM media_tags WHERE"
               " media_tags.media = media.id AND media_tags.tag IN (") +
           tagIdsOf(term, &values) + QLatin1String("))");
    // A plain one is never a piece of the title either (the user,
    // 2026-12-18: "-car não pode aparecer").
    if (term.ns.isEmpty()) {
      sql += QLatin1String(" AND media.title NOT LIKE ? ESCAPE '\\'");
      values.append(QLatin1Char('%') + likeText(term.name) + QLatin1Char('%'));
    }
  }
  sql += QLatin1String(
      " GROUP BY media.id ORDER BY MAX(hit.title) DESC, media.id DESC"
      " LIMIT ?");

  QList<Candidate> found;
  const QMutexLocker lock(&mutex_);
  if (!db_) return found;
  Statement select(db_, sql.toUtf8().constData());
  if (!select) {
    owl::core::applog::warning(owl::core::applog::kLibrary,
                               "media.db: search: {}", sqlite3_errmsg(db_));
    return found;
  }
  int column = 1;
  for (const QString& value : std::as_const(values)) {
    select.bind(column++, value);
  }
  select.bind(column, qint64{limit});
  QHash<qint64, qsizetype> at;  // A medium's place in found, by its id.
  while (sqlite3_step(select.get()) == SQLITE_ROW) {
    Candidate medium;
    medium.id = sqlite3_column_int64(select.get(), 0);
    medium.path = select.text(1);
    medium.title = select.text(2);
    medium.kind = select.text(3);
    medium.modified = sqlite3_column_int64(select.get(), 4);
    medium.size = sqlite3_column_int64(select.get(), 5);
    medium.byTitle = sqlite3_column_int(select.get(), 6) != 0;
    at.insert(medium.id, found.size());
    found.append(medium);
  }
  // Their tags, all of them: the points count those the query didn't hit.
  const QList<qint64> ids = at.keys();
  for (qsizetype from = 0; from < ids.size(); from += kBatch) {
    const QList<qint64> batch = ids.mid(from, kBatch);
    QString in = QStringLiteral("?");
    in += QStringLiteral(", ?").repeated(batch.size() - 1);
    const QByteArray tags_sql =
        (QLatin1String("SELECT media_tags.media, tags.type, tags.name FROM"
                       " media_tags JOIN tags ON tags.id = media_tags.tag"
                       " WHERE media_tags.media IN (") +
         in + QLatin1Char(')'))
            .toUtf8();
    Statement tags(db_, tags_sql.constData());
    for (qsizetype i = 0; i < batch.size(); ++i) {
      tags.bind(static_cast<int>(i + 1), batch.at(i));
    }
    while (tags && sqlite3_step(tags.get()) == SQLITE_ROW) {
      found[at.value(sqlite3_column_int64(tags.get(), 0))].tags.append(
          owl::library::post::PostTag{tags.text(1), tags.text(2)});
    }
  }
  return found;
}

QStringList MediaDb::pathsTagged(
    const QList<owl::library::search::Term>& terms) const {
  if (terms.isEmpty()) return {};
  QStringList values;
  QStringList ins;
  for (const owl::library::search::Term& term : terms) {
    ins.append(tagIdsOf(term, &values));
  }
  const QByteArray sql =
      (QLatin1String("SELECT DISTINCT media.path FROM media_tags JOIN media"
                     " ON media.id = media_tags.media WHERE media_tags.tag"
                     " IN (") +
       ins.join(QLatin1String(" UNION ")) + QLatin1Char(')'))
          .toUtf8();
  QStringList paths;
  const QMutexLocker lock(&mutex_);
  if (!db_) return paths;
  Statement select(db_, sql.constData());
  if (!select) {
    owl::core::applog::warning(owl::core::applog::kLibrary,
                               "media.db: excluded paths: {}",
                               sqlite3_errmsg(db_));
    return paths;
  }
  int column = 1;
  for (const QString& value : std::as_const(values)) {
    select.bind(column++, value);
  }
  while (sqlite3_step(select.get()) == SQLITE_ROW) paths.append(select.text(0));
  return paths;
}

QList<MediaDb::TagUse> MediaDb::suggestions(const QString& prefix,
                                            int limit) const {
  QList<TagUse> found;
  if (prefix.isEmpty() || limit <= 0) return found;
  const QMutexLocker lock(&mutex_);
  if (!db_) return found;
  Statement select(db_,
                   "SELECT name, type AS ns, uses FROM tags WHERE id IN (SELECT"
                   " rowid FROM tag_name_fts WHERE tag_name_fts MATCH ?)"
                   " AND name LIKE ? ESCAPE '\\' AND uses > 0"
                   " ORDER BY uses DESC, name LIMIT ?");
  if (!select) return found;
  const QString lower = prefix.toLower();
  select.bind(1,
              QLatin1String("name : ") + ftsString(lower) + QLatin1Char('*'));
  select.bind(2, likeText(lower) + QLatin1Char('%'));
  select.bind(3, qint64{limit});
  while (sqlite3_step(select.get()) == SQLITE_ROW) {
    // The row's columns are TagUse's fields (type AS ns): reflect-cpp
    // builds it, each column read by its field's type.
    found.append(sqlrow::rowAs<TagUse>(select.get()));
  }
  return found;
}

QList<TagEntry> MediaDb::allTags(qint64* stamp) const {
  QList<TagEntry> found;
  const QMutexLocker lock(&mutex_);
  if (!db_) return found;
  if (stamp != nullptr) {
    Statement read(db_, "SELECT n FROM tag_stamp");
    *stamp = read && sqlite3_step(read.get()) == SQLITE_ROW
                 ? sqlite3_column_int64(read.get(), 0)
                 : 0;
  }
  Statement select(db_,
                   "SELECT name, type AS ns, uses FROM tags WHERE uses > 0"
                   " ORDER BY uses DESC, name");
  if (!select) return found;
  while (sqlite3_step(select.get()) == SQLITE_ROW) {
    found.append(sqlrow::rowAs<TagEntry>(select.get()));
  }
  return found;
}

qint64 MediaDb::tagStamp() const {
  const QMutexLocker lock(&mutex_);
  if (!db_) return 0;
  Statement read(db_, "SELECT n FROM tag_stamp");
  return read && sqlite3_step(read.get()) == SQLITE_ROW
             ? sqlite3_column_int64(read.get(), 0)
             : 0;
}

void MediaDb::setTagsChanged(std::function<void()> changed) {
  tags_changed_ = std::move(changed);
}

QHash<QString, QList<owl::library::post::PostTag>> MediaDb::tagsOf(
    const QStringList& paths) const {
  QHash<QString, QList<owl::library::post::PostTag>> found;
  const QMutexLocker lock(&mutex_);
  if (!db_) return found;
  for (qsizetype from = 0; from < paths.size(); from += kBatch) {
    const QStringList batch = paths.mid(from, kBatch);
    QString in = QStringLiteral("?");
    in += QStringLiteral(", ?").repeated(batch.size() - 1);
    const QByteArray sql =
        (QLatin1String("SELECT media.path, tags.type, tags.name FROM media"
                       " JOIN media_tags ON media_tags.media = media.id"
                       " JOIN tags ON tags.id = media_tags.tag"
                       " WHERE media.path IN (") +
         in + QLatin1Char(')'))
            .toUtf8();
    Statement select(db_, sql.constData());
    for (qsizetype i = 0; i < batch.size(); ++i) {
      select.bind(static_cast<int>(i + 1), batch.at(i));
    }
    while (select && sqlite3_step(select.get()) == SQLITE_ROW) {
      found[select.text(0)].append(
          owl::library::post::PostTag{select.text(1), select.text(2)});
    }
  }
  return found;
}

}  // namespace owl::library::database
