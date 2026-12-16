// SPDX-License-Identifier: BSD-3-Clause

#include <sqlite3.h>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLatin1String>
#include <QList>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <algorithm>
#include <thread>
#include <vector>

#include "entryorder.h"
#include "mediadb.h"
#include "searchquery.h"

namespace {

owl::library::FileFacts facts(qint64 size, qint64 modified,
                              const QString& folder) {
  owl::library::FileFacts kept;
  kept.size = size;
  kept.modified = modified;
  kept.folder = folder;
  return kept;
}

// The tables of the database at path, and its schema version, read without
// MediaDb.
QStringList tablesOf(const QString& path, int* version) {
  QStringList tables;
  sqlite3* db = nullptr;
  if (sqlite3_open_v2(path.toUtf8().constData(), &db, SQLITE_OPEN_READONLY,
                      nullptr) != SQLITE_OK) {
    sqlite3_close(db);
    return tables;
  }
  sqlite3_stmt* query = nullptr;
  sqlite3_prepare_v2(db, "SELECT name FROM sqlite_master WHERE type = 'table'",
                     -1, &query, nullptr);
  while (sqlite3_step(query) == SQLITE_ROW) {
    tables.append(QString::fromUtf8(
        static_cast<const char*>(sqlite3_column_blob(query, 0)),
        sqlite3_column_bytes(query, 0)));
  }
  sqlite3_finalize(query);
  sqlite3_prepare_v2(db, "PRAGMA user_version", -1, &query, nullptr);
  if (sqlite3_step(query) == SQLITE_ROW)
    *version = sqlite3_column_int(query, 0);
  sqlite3_finalize(query);
  sqlite3_close(db);
  return tables;
}

// A small file at path, as a download leaves one.
bool writeFile(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::WriteOnly) && file.write("data") == 4;
}

// A post as an image board's download keeps it.
owl::library::database::MediaDb::KeptPost keptPost(const QString& path,
                                                   const QString& tag) {
  owl::library::database::MediaDb::KeptPost post;
  post.path = path;
  post.sha256 = QStringLiteral(
      "9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08");
  post.info.site = QStringLiteral("rule34");
  post.info.id = QStringLiteral("19445441");
  post.info.post = QUrl(QStringLiteral(
      "https://rule34.xxx/index.php?page=post&s=view&id=19445441"));
  post.info.source = QUrl(QStringLiteral("https://x.com/someone/status/1"));
  post.info.file =
      QUrl(QStringLiteral("https://api-cdn.rule34.xxx/images/1/"
                          "e1f777e9f979b6b26ee3513936a012b8.jpg"));
  post.info.md5 = QStringLiteral("e1f777e9f979b6b26ee3513936a012b8");
  post.info.tags = {
      {QStringLiteral("character"), QStringLiteral("air_shakur_(umamusume)")},
      {QStringLiteral("series"), QStringLiteral("umamusume")},
      {QString(), tag},
      {QStringLiteral("rating"), QStringLiteral("questionable")}};
  return post;
}

// The same tags, whatever their order.
bool sameTags(QList<owl::library::post::PostTag> a,
              QList<owl::library::post::PostTag> b) {
  const auto byText = [](const owl::library::post::PostTag& x,
                         const owl::library::post::PostTag& y) {
    return x.text() < y.text();
  };
  std::ranges::sort(a, byText);
  std::ranges::sort(b, byText);
  return a == b;
}

// Runs sql on the database at path, without MediaDb.
void execute(const QString& path, const char* sql) {
  sqlite3* db = nullptr;
  sqlite3_open(path.toUtf8().constData(), &db);
  sqlite3_exec(db, sql, nullptr, nullptr, nullptr);
  sqlite3_close(db);
}

// The columns of table, in order, read without MediaDb.
QStringList columnsOf(const QString& path, const char* table) {
  QStringList columns;
  sqlite3* db = nullptr;
  if (sqlite3_open_v2(path.toUtf8().constData(), &db, SQLITE_OPEN_READONLY,
                      nullptr) != SQLITE_OK) {
    sqlite3_close(db);
    return columns;
  }
  const QByteArray sql = QByteArray("PRAGMA table_info(") + table + ')';
  sqlite3_stmt* query = nullptr;
  sqlite3_prepare_v2(db, sql.constData(), -1, &query, nullptr);
  while (sqlite3_step(query) == SQLITE_ROW) {
    columns.append(QString::fromUtf8(
        static_cast<const char*>(sqlite3_column_blob(query, 1)),
        sqlite3_column_bytes(query, 1)));
  }
  sqlite3_finalize(query);
  sqlite3_close(db);
  return columns;
}

// The first column of each row sql gives on the database at path, as
// numbers, read without MediaDb.
QList<qint64> numbersOf(const QString& path, const char* sql) {
  QList<qint64> numbers;
  sqlite3* db = nullptr;
  sqlite3_open(path.toUtf8().constData(), &db);
  sqlite3_stmt* query = nullptr;
  sqlite3_prepare_v2(db, sql, -1, &query, nullptr);
  while (sqlite3_step(query) == SQLITE_ROW) {
    numbers.append(sqlite3_column_int64(query, 0));
  }
  sqlite3_finalize(query);
  sqlite3_close(db);
  return numbers;
}

// A file a walk found at path, and the tags read inside it.
void putMedium(owl::library::database::MediaDb& db, const QString& path,
               const QStringList& tags) {
  db.putFiles({{path, facts(1, 2, QStringLiteral("/m"))}});
  QList<owl::library::post::PostTag> kept;
  for (const QString& tag : tags) {
    const qsizetype colon = tag.indexOf(QLatin1Char(':'));
    kept.append({colon > 0 ? tag.left(colon) : QString(),
                 colon > 0 ? tag.mid(colon + 1) : tag});
  }
  QVERIFY(db.putFileTags(path, 2, kept));
}

// The paths of what query finds, in the order found.
QStringList found(const owl::library::database::MediaDb& db,
                  const QString& query, const QString& kind = {}) {
  QStringList paths;
  for (const owl::library::database::MediaDb::Candidate& medium : db.candidates(
           owl::library::search::SearchQuery::parse(query), kind, 500)) {
    paths.append(medium.path);
  }
  return paths;
}

// The schema of version 2, as the app before the search made it.
constexpr char kSchemaTwo[] =
    "CREATE TABLE files (path TEXT PRIMARY KEY, folder TEXT NOT NULL,"
    " size INTEGER NOT NULL, modified INTEGER NOT NULL) WITHOUT ROWID;"
    "CREATE TABLE media (id INTEGER PRIMARY KEY, path TEXT UNIQUE,"
    " origin TEXT UNIQUE, fingerprint TEXT, sha256 TEXT, md5 TEXT);"
    "CREATE TABLE tags (id INTEGER PRIMARY KEY, name TEXT NOT NULL,"
    " type TEXT NOT NULL DEFAULT '', UNIQUE (name, type));"
    "CREATE TABLE media_tags (media INTEGER NOT NULL REFERENCES media (id)"
    " ON DELETE CASCADE, tag INTEGER NOT NULL REFERENCES tags (id) ON DELETE"
    " CASCADE, PRIMARY KEY (media, tag)) WITHOUT ROWID;"
    "CREATE TABLE media_urls (media INTEGER NOT NULL REFERENCES media (id)"
    " ON DELETE CASCADE, url TEXT NOT NULL, kind TEXT NOT NULL,"
    " PRIMARY KEY (media, url)) WITHOUT ROWID;"
    "PRAGMA user_version = 2;";

}  // namespace

// The app's database (media.db): what the files say, for the drawer's
// sort, and room for the posts' tags.
class TestMediaDb : public QObject {
  Q_OBJECT

 private slots:
  // The SQLite built in has FTS5: the search's indexes (schema 3) need it
  // (cmake/sqlitefts5.cmake checks the header; this, the library).
  void sqliteHasFts5() { QVERIFY(sqlite3_compileoption_used("ENABLE_FTS5")); }

  void keepsWhatAFileSays() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    QVERIFY(db.isOpen());
    db.putFiles(
        {{QStringLiteral("/m/a.mp4"), facts(10, 1000, QStringLiteral("/m"))}});
    const std::optional<owl::library::FileFacts> kept =
        db.file(QStringLiteral("/m/a.mp4"));
    QVERIFY(kept.has_value());
    QCOMPARE(kept->size, 10);
    QCOMPARE(kept->modified, 1000);
    QCOMPARE(kept->folder, QStringLiteral("/m"));
    QVERIFY(!db.file(QStringLiteral("/m/none.mp4")).has_value());
  }

  // Written again: the new facts replace the old.
  void aFileWrittenAgainIsReplaced() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    db.putFiles(
        {{QStringLiteral("/m/a.mp4"), facts(10, 1000, QStringLiteral("/m"))}});
    db.putFiles(
        {{QStringLiteral("/m/a.mp4"), facts(20, 2000, QStringLiteral("/m"))}});
    QCOMPARE(db.file(QStringLiteral("/m/a.mp4"))->size, 20);
    QCOMPARE(db.file(QStringLiteral("/m/a.mp4"))->modified, 2000);
  }

  // Kept for the next run of the app.
  void itIsKeptForTheNextRun() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    {
      owl::library::database::MediaDb db(path);
      db.putFiles({{QStringLiteral("/m/a.mp4"),
                    facts(10, 1000, QStringLiteral("/m"))}});
    }
    owl::library::database::MediaDb db(path);
    QCOMPARE(db.file(QStringLiteral("/m/a.mp4"))->size, 10);
  }

  // The posts' tags (the Image Board Helper's downloads, a later step) have
  // their tables already, tied to a medium's id, not to its path (the
  // user's call: a file moved or renamed outside the app keeps its tags):
  // media (its path now, its origin, a site's post, and a fingerprint of
  // its content, which find it again), tags with their type, and which
  // medium has which; since version 2, each medium's SHA-256 and md5 and
  // its URLs (the post, its source, the file), Hydrus-style.
  void theTagsHaveTheirTables() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    {
      owl::library::database::MediaDb db(path);
    }
    int version = 0;
    const QStringList tables = tablesOf(path, &version);
    for (const char* table :
         {"files", "media", "tags", "media_tags", "media_urls"}) {
      QVERIFY2(tables.contains(QLatin1String(table)),
               qPrintable(tables.join(u',')));
    }
    QCOMPARE(
        columnsOf(path, "media"),
        QStringList({QStringLiteral("id"), QStringLiteral("path"),
                     QStringLiteral("origin"), QStringLiteral("fingerprint"),
                     QStringLiteral("sha256"), QStringLiteral("md5"),
                     QStringLiteral("title"), QStringLiteral("kind")}));
    QCOMPARE(columnsOf(path, "media_tags"),
             QStringList({QStringLiteral("media"), QStringLiteral("tag")}));
    for (const char* table : {"media_title_fts", "tag_name_fts"}) {
      QVERIFY2(tables.contains(QLatin1String(table)),
               qPrintable(tables.join(u',')));
    }
    QVERIFY(columnsOf(path, "tags").contains(QStringLiteral("uses")));
    QVERIFY(columnsOf(path, "files").contains(QStringLiteral("tags_read")));
    // Schema 4: the tags' stamp, one row from 0.
    QVERIFY(tables.contains(QStringLiteral("tag_stamp")));
    QCOMPARE(numbersOf(path, "SELECT n FROM tag_stamp"), QList<qint64>({0}));
    QCOMPARE(version, 4);
  }

  // The walks write from their thread, the sort from others: none lost.
  void writesFromSeveralThreads() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
      threads.emplace_back([&db, t] {
        for (int i = 0; i < 50; ++i) {
          db.putFiles({{QStringLiteral("/m/%1-%2.mp4").arg(t).arg(i),
                        facts(i, t, QStringLiteral("/m"))}});
        }
      });
    }
    for (std::thread& thread : threads) thread.join();
    for (int t = 0; t < 4; ++t) {
      for (int i = 0; i < 50; ++i) {
        QVERIFY(db.file(QStringLiteral("/m/%1-%2.mp4").arg(t).arg(i)));
      }
    }
  }

  // Every post kept, by its page, at once: what the server's /v1/known
  // asks about a whole page of the script's.
  void postOriginsListsEveryPage() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    QVERIFY(db.postOrigins().isEmpty());
    owl::library::database::MediaDb::KeptPost post =
        keptPost(QStringLiteral("/m/a.jpg"), QStringLiteral("landscape"));
    QVERIFY(db.putPost(post));
    post.path = QStringLiteral("/m/b.jpg");
    post.info.id = QStringLiteral("7");
    post.info.post = QUrl(
        QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=7"));
    QVERIFY(db.putPost(post));
    db.putFiles({{QStringLiteral("/m/c.mp4"),
                  facts(1, 1, QStringLiteral("/m"))}});
    QCOMPARE(db.postOrigins(),
             QSet<QString>(
                 {QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&"
                                 "id=19445441"),
                  QStringLiteral(
                      "https://rule34.xxx/index.php?page=post&s=view&id=7")}));
  }

  // An image board's post: found again by its page and by its file, the
  // same tags, hashes and URLs.
  void postRoundTrip() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    const owl::library::database::MediaDb::KeptPost post =
        keptPost(QStringLiteral("/m/a.jpg"), QStringLiteral("landscape"));
    QVERIFY(db.putPost(post));
    for (const std::optional<owl::library::database::MediaDb::KeptPost>& kept :
         {db.postByUrl(post.info.post), db.postOfFile(post.path)}) {
      QVERIFY(kept.has_value());
      QCOMPARE(kept->path, post.path);
      QCOMPARE(kept->sha256, post.sha256);
      QCOMPARE(kept->info.md5, post.info.md5);
      QCOMPARE(kept->info.post, post.info.post);
      QCOMPARE(kept->info.source, post.info.source);
      QCOMPARE(kept->info.file, post.info.file);
      QVERIFY(sameTags(kept->info.tags, post.info.tags));
    }
    QVERIFY(!db.postOfFile(QStringLiteral("/m/other.jpg")));
  }

  // A version 1 database (the app before the posts) opens as the latest,
  // what it kept still there.
  void versionOneGrowsToTwo() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    execute(path,
            "CREATE TABLE files (path TEXT PRIMARY KEY, folder TEXT NOT NULL,"
            " size INTEGER NOT NULL, modified INTEGER NOT NULL) WITHOUT ROWID;"
            "CREATE TABLE media (id INTEGER PRIMARY KEY, path TEXT UNIQUE,"
            " origin TEXT UNIQUE, fingerprint TEXT);"
            "CREATE TABLE tags (id INTEGER PRIMARY KEY, name TEXT NOT NULL,"
            " type TEXT NOT NULL DEFAULT '', UNIQUE (name, type));"
            "CREATE TABLE media_tags (media INTEGER NOT NULL, tag INTEGER NOT"
            " NULL, PRIMARY KEY (media, tag)) WITHOUT ROWID;"
            "INSERT INTO files VALUES ('/m/old.mp4', '/m', 7, 8);"
            "PRAGMA user_version = 1;");
    {
      owl::library::database::MediaDb db(path);
      QVERIFY(db.isOpen());
      const std::optional<owl::library::FileFacts> old =
          db.file(QStringLiteral("/m/old.mp4"));
      QVERIFY(old.has_value());
      QCOMPARE(old->size, qint64{7});
      QVERIFY(db.putPost(
          keptPost(QStringLiteral("/m/a.jpg"), QStringLiteral("landscape"))));
    }
    int version = 0;
    QVERIFY(tablesOf(path, &version).contains(QStringLiteral("media_urls")));
    QCOMPARE(version, 4);
  }

  // A version 2 database (the app before the search) opens as version 4:
  // the post still there, and each of its tags counted once.
  void schema2Migrates() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    execute(path, kSchemaTwo);
    execute(path,
            "INSERT INTO media (id, path, origin) VALUES"
            " (1, '/m/a.jpg', 'https://rule34.xxx/?id=1');"
            "INSERT INTO tags (id, name, type) VALUES (1, 'blonde', ''),"
            " (2, 'fulano', 'creator');"
            "INSERT INTO media_tags VALUES (1, 1), (1, 2);");
    {
      owl::library::database::MediaDb db(path);
      QVERIFY(db.isOpen());
      QVERIFY(db.postOfFile(QStringLiteral("/m/a.jpg")).has_value());
    }
    int version = 0;
    tablesOf(path, &version);
    QCOMPARE(version, 4);
    QCOMPARE(numbersOf(path, "SELECT uses FROM tags ORDER BY id"),
             QList<qint64>({1, 1}));
    // The stamp starts after the tags already there (schema 4 over 3).
    QCOMPARE(numbersOf(path, "SELECT COUNT(*) FROM tag_stamp"),
             QList<qint64>({1}));
    // The index was built from the tags already there.
    QCOMPARE(numbersOf(path,
                       "SELECT rowid FROM tag_name_fts WHERE tag_name_fts"
                       " MATCH '\"blonde\"'"),
             QList<qint64>({1}));
  }

  // tags.uses follows the links: a post adds one to each of its tags, and
  // the medium gone takes it back.
  void usesFollowsLinks() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    {
      owl::library::database::MediaDb db(path);
      QVERIFY(db.putPost(
          keptPost(QStringLiteral("/m/a.jpg"), QStringLiteral("landscape"))));
    }
    QCOMPARE(numbersOf(path, "SELECT uses FROM tags WHERE name = 'landscape'"),
             QList<qint64>({1}));
    execute(path, "PRAGMA foreign_keys = ON; DELETE FROM media;");
    QCOMPARE(numbersOf(path, "SELECT DISTINCT uses FROM tags"),
             QList<qint64>({0}));
  }

  // A piece of a title, anywhere in it, finds the medium.
  void titleFtsFindsAPiece() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    {
      owl::library::database::MediaDb db(path);
    }
    execute(path,
            "INSERT INTO media (id, path, title) VALUES"
            " (7, '/m/f.jpg', 'fotos_praia_2024.jpg');");
    QCOMPARE(numbersOf(path,
                       "SELECT rowid FROM media_title_fts WHERE"
                       " media_title_fts MATCH '\"praia\"'"),
             QList<qint64>({7}));
    execute(path, "UPDATE media SET title = 'campo.jpg' WHERE id = 7;");
    QVERIFY(numbersOf(path,
                      "SELECT rowid FROM media_title_fts WHERE"
                      " media_title_fts MATCH '\"praia\"'")
                .isEmpty());
  }

  // A tag by the start of its name, from the prefix index.
  void tagFtsFindsByPrefix() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    {
      owl::library::database::MediaDb db(path);
    }
    execute(path,
            "INSERT INTO tags (id, name) VALUES (1, 'blue_eyes'),"
            " (2, 'green_eyes');");
    QCOMPARE(numbersOf(path,
                       "SELECT rowid FROM tag_name_fts WHERE tag_name_fts"
                       " MATCH 'name : \"blu\"*'"),
             QList<qint64>({1}));
  }

  // A board's name with punctuation in it is one term, found whole, and
  // none of its pieces alone finds it.
  void tagWithPunctuationIsOneTerm() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    {
      owl::library::database::MediaDb db(path);
    }
    execute(path,
            "INSERT INTO tags (id, name, type) VALUES"
            " (1, 'dy.jpeg_(gmmarady)_(artist)', 'creator');");
    QCOMPARE(numbersOf(path,
                       "SELECT rowid FROM tag_name_fts WHERE tag_name_fts"
                       " MATCH '\"dy.jpeg_(gmmarady)_(artist)\"'"),
             QList<qint64>({1}));
    QVERIFY(numbersOf(path,
                      "SELECT rowid FROM tag_name_fts WHERE tag_name_fts"
                      " MATCH '\"gmmarady\"'")
                .isEmpty());
  }

  // A file a walk found is a medium the search finds by its name, and no
  // post.
  void walkedFilesAreSearchable() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    {
      owl::library::database::MediaDb db(path);
      db.putFiles({{QStringLiteral("/m/fotos_praia.gif"),
                    facts(1, 2, QStringLiteral("/m"))}});
      QVERIFY(!db.postOfFile(QStringLiteral("/m/fotos_praia.gif")));
    }
    QCOMPARE(numbersOf(path,
                       "SELECT rowid FROM media_title_fts WHERE"
                       " media_title_fts MATCH '\"praia\"'")
                 .size(),
             1);
    QCOMPARE(numbersOf(path, "SELECT COUNT(*) FROM media WHERE kind = 'gif'"),
             QList<qint64>({1}));
  }

  // A post downloaded where a walk had found the file already: one medium,
  // its path kept, the post's tags on it.
  void postKeepsTheWalkedPath() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    {
      owl::library::database::MediaDb db(path);
      db.putFiles(
          {{QStringLiteral("/m/a.jpg"), facts(1, 2, QStringLiteral("/m"))}});
      QVERIFY(db.putPost(
          keptPost(QStringLiteral("/m/a.jpg"), QStringLiteral("landscape"))));
      const std::optional<owl::library::database::MediaDb::KeptPost> kept =
          db.postOfFile(QStringLiteral("/m/a.jpg"));
      QVERIFY(kept.has_value());
      QVERIFY(kept->info.tags.contains(
          owl::library::post::PostTag{QString(), QStringLiteral("landscape")}));
      // The walk again changes nothing of the post.
      db.putFiles(
          {{QStringLiteral("/m/a.jpg"), facts(1, 2, QStringLiteral("/m"))}});
      QVERIFY(db.postOfFile(QStringLiteral("/m/a.jpg")).has_value());
    }
    QCOMPARE(numbersOf(path, "SELECT COUNT(*) FROM media"), QList<qint64>({1}));
    QCOMPARE(numbersOf(path,
                       "SELECT COUNT(*) FROM media WHERE path = '/m/a.jpg'"
                       " AND title = 'a.jpg' AND kind = 'image'"),
             QList<qint64>({1}));
  }

  // The tags inside a file join its post's, none twice.
  void fileTagsJoinThePost() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    {
      owl::library::database::MediaDb db(path);
      db.putFiles(
          {{QStringLiteral("/m/a.jpg"), facts(1, 2, QStringLiteral("/m"))}});
      QVERIFY(db.putPost(
          keptPost(QStringLiteral("/m/a.jpg"), QStringLiteral("blonde"))));
      QVERIFY(db.putFileTags(QStringLiteral("/m/a.jpg"), 2,
                             {{QString(), QStringLiteral("blonde")},
                              {QString(), QStringLiteral("smile")}}));
      const std::optional<owl::library::database::MediaDb::KeptPost> kept =
          db.postOfFile(QStringLiteral("/m/a.jpg"));
      QVERIFY(kept.has_value());
      QCOMPARE(kept->info.tags.size(), 5);  // The post's four, and smile.
    }
    QCOMPARE(numbersOf(path, "SELECT uses FROM tags WHERE name = 'blonde'"),
             QList<qint64>({1}));
    QCOMPARE(numbersOf(path, "SELECT uses FROM tags WHERE name = 'smile'"),
             QList<qint64>({1}));
  }

  // tagsReadAt() is the modified the tags were read at, and a walk again
  // keeps it.
  void tagsReadAtIsTheModified() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    const QString file = QStringLiteral("/m/b.mp4");
    db.putFiles({{file, facts(1, 40, QStringLiteral("/m"))}});
    QVERIFY(!db.tagsReadAt(file));
    QVERIFY(db.putFileTags(file, 40, {{QString(), QStringLiteral("smile")}}));
    QCOMPARE(db.tagsReadAt(file), std::optional<qint64>(40));
    db.putFiles({{file, facts(1, 40, QStringLiteral("/m"))}});
    QCOMPARE(db.tagsReadAt(file), std::optional<qint64>(40));
  }

  // Settings' "Redo all" (2026-12-14, "refazer tudo com db novo"): an
  // empty database in place, which takes writes, and the old one kept
  // beside it as media.db.bak.
  void resetStartsEmptyAndKeepsBackup() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    owl::library::database::MediaDb db(path);
    const QString file = QStringLiteral("/m/c.mp4");
    db.putFiles({{file, facts(1, 40, QStringLiteral("/m"))}});
    QVERIFY(db.putFileTags(file, 40, {{QStringLiteral("artist"),
                                       QStringLiteral("x")}}));
    QCOMPARE(db.allTags().size(), 1);
    QVERIFY(db.reset());
    QVERIFY(db.isOpen());
    QVERIFY(db.allTags().isEmpty());
    QVERIFY(QFile::exists(path + QStringLiteral(".bak")));
    db.putFiles({{file, facts(1, 40, QStringLiteral("/m"))}});
    QVERIFY(db.putFileTags(file, 40, {{QStringLiteral("character"),
                                       QStringLiteral("y")}}));
    QCOMPARE(db.allTags().size(), 1);
    QCOMPARE(db.allTags().first().name, QStringLiteral("y"));
    // A second reset replaces the backup: one copy only.
    QVERIFY(db.reset());
    QVERIFY(db.allTags().isEmpty());
  }

  // A term finds by the title and by the tags; the title's first, and each
  // medium once, with all its tags.
  void candidatesByTitleAndTag() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    putMedium(db, QStringLiteral("/m/1.jpg"), {QStringLiteral("blonde")});
    putMedium(db, QStringLiteral("/m/blonde_beach.jpg"),
              {QStringLiteral("blonde"), QStringLiteral("smile")});
    putMedium(db, QStringLiteral("/m/3.jpg"), {QStringLiteral("smile")});
    QCOMPARE(found(db, QStringLiteral("blonde")),
             QStringList({QStringLiteral("/m/blonde_beach.jpg"),
                          QStringLiteral("/m/1.jpg")}));
    const QList<owl::library::database::MediaDb::Candidate> both =
        db.candidates(
            owl::library::search::SearchQuery::parse(QStringLiteral("blonde")),
            {}, 500);
    QVERIFY(both.at(0).byTitle);
    QVERIFY(!both.at(1).byTitle);
    QCOMPARE(both.at(0).tags.size(), 2);
    // A namespace's term only by a tag of it.
    putMedium(db, QStringLiteral("/m/4.jpg"),
              {QStringLiteral("creator:fulano")});
    putMedium(db, QStringLiteral("/m/5.jpg"),
              {QStringLiteral("series:fulano")});
    QCOMPARE(found(db, QStringLiteral("creator:fulano")),
             QStringList({QStringLiteral("/m/4.jpg")}));
    QCOMPARE(found(db, QStringLiteral("fulano")).size(), 2);
    // A prefix, and a file no walk found any more.
    QCOMPARE(found(db, QStringLiteral("smi*")).size(), 2);
    QVERIFY(found(db, QStringLiteral("blond")).size() == 1);  // Title only.
  }

  void excludedTagRemoves() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    putMedium(db, QStringLiteral("/m/1.jpg"),
              {QStringLiteral("blonde"), QStringLiteral("short_hair")});
    putMedium(db, QStringLiteral("/m/2.jpg"), {QStringLiteral("blonde")});
    QCOMPARE(found(db, QStringLiteral("blonde -short_hair")),
             QStringList({QStringLiteral("/m/2.jpg")}));
    QCOMPARE(found(db, QStringLiteral("blonde -short*")),
             QStringList({QStringLiteral("/m/2.jpg")}));
  }

  // A term of 2 letters, which the trigram doesn't index, still finds the
  // title; LIKE's own letters are text.
  void shortTermMatchesTitle() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    putMedium(db, QStringLiteral("/m/go_pro_clip.mp4"), {});
    putMedium(db, QStringLiteral("/m/gxo.mp4"), {});
    QCOMPARE(found(db, QStringLiteral("go")),
             QStringList({QStringLiteral("/m/go_pro_clip.mp4")}));
    QCOMPARE(found(db, QStringLiteral("o_")),
             QStringList({QStringLiteral("/m/go_pro_clip.mp4")}));
  }

  // What the user types never reaches FTS5 as its operators.
  void operatorsInTextAreLiteral() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    putMedium(db, QStringLiteral("/m/cats OR dogs.jpg"), {});
    putMedium(db, QStringLiteral("/m/say \"hi\".jpg"), {});
    putMedium(db, QStringLiteral("/m/a NEAR b.jpg"), {});
    putMedium(db, QStringLiteral("/m/x*y (1).jpg"), {});
    QCOMPARE(found(db, QStringLiteral("OR")),
             QStringList({QStringLiteral("/m/cats OR dogs.jpg")}));
    QCOMPARE(found(db, QStringLiteral("\"hi\"")),
             QStringList({QStringLiteral("/m/say \"hi\".jpg")}));
    QCOMPARE(found(db, QStringLiteral("NEAR")),
             QStringList({QStringLiteral("/m/a NEAR b.jpg")}));
    QCOMPARE(found(db, QStringLiteral("x*y")),
             QStringList({QStringLiteral("/m/x*y (1).jpg")}));
    QCOMPARE(found(db, QStringLiteral("(1)")),
             QStringList({QStringLiteral("/m/x*y (1).jpg")}));
    QVERIFY(found(db, QStringLiteral("AND")).isEmpty());
    QCOMPARE(found(db, QStringLiteral("(")),
             QStringList({QStringLiteral("/m/x*y (1).jpg")}));
  }

  void kindFilters() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    putMedium(db, QStringLiteral("/m/a.jpg"), {QStringLiteral("x")});
    putMedium(db, QStringLiteral("/m/b.gif"), {QStringLiteral("x")});
    putMedium(db, QStringLiteral("/m/c.mp4"), {QStringLiteral("x")});
    QCOMPARE(found(db, QStringLiteral("x"), QStringLiteral("image")),
             QStringList({QStringLiteral("/m/a.jpg")}));
    QCOMPARE(found(db, QStringLiteral("x"), QStringLiteral("gif")),
             QStringList({QStringLiteral("/m/b.gif")}));
    QCOMPARE(found(db, QStringLiteral("x"), QStringLiteral("animated")).size(),
             2);
    QCOMPARE(found(db, QStringLiteral("x")).size(), 3);
  }

  // By the start of the name, the most used first, at most the limit.
  void suggestionsByUses() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    putMedium(db, QStringLiteral("/m/1.jpg"),
              {QStringLiteral("blue_eyes"), QStringLiteral("blue_sky"),
               QStringLiteral("x_blue")});
    putMedium(db, QStringLiteral("/m/2.jpg"),
              {QStringLiteral("blue_eyes"), QStringLiteral("character:blu")});
    for (int i = 0; i < 12; ++i) {
      putMedium(db, QStringLiteral("/m/n%1.jpg").arg(i),
                {QStringLiteral("blu_%1").arg(i)});
    }
    const QList<owl::library::database::MediaDb::TagUse> hints =
        db.suggestions(QStringLiteral("Blu"), 10);
    QCOMPARE(hints.size(), 10);
    QCOMPARE(hints.at(0), (owl::library::database::MediaDb::TagUse{
                              QStringLiteral("blue_eyes"), QString(), 2}));
    QCOMPARE(db.suggestions(QStringLiteral("blue_"), 10).size(), 2);
    QVERIFY(db.suggestions(QStringLiteral("\""), 10).isEmpty());
  }

  // The tags of many paths, in batches.
  void tagsOfManyPaths() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    QStringList paths;
    for (int i = 0; i < 1200; ++i) {
      paths.append(QStringLiteral("/m/%1.jpg").arg(i));
    }
    putMedium(db, paths.first(), {QStringLiteral("first")});
    putMedium(db, paths.at(700), {QStringLiteral("middle")});
    putMedium(db, paths.last(), {QStringLiteral("last")});
    const QHash<QString, QList<owl::library::post::PostTag>> tags =
        db.tagsOf(paths);
    QCOMPARE(tags.size(), 3);
    QCOMPARE(tags.value(paths.last()),
             QList<owl::library::post::PostTag>(
                 {{QString(), QStringLiteral("last")}}));
  }

  void movePathFollowsTheFile() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    const QString from = dir.filePath(QStringLiteral("a.webm"));
    const QString to = dir.filePath(QStringLiteral("b/a.mp4"));
    QVERIFY(writeFile(from));
    QVERIFY(db.putPost(keptPost(from, QStringLiteral("landscape"))));
    QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("b"))));
    QVERIFY(QFile::rename(from, to));
    db.movePath(from, to);
    QVERIFY(db.postOfFile(to).has_value());
    QVERIFY(!db.postOfFile(from).has_value());
    // Found where it is now, under its new name, before any walk.
    const QList<owl::library::database::MediaDb::Candidate> hits =
        db.candidates(owl::library::search::SearchQuery::parse(
                          QStringLiteral("landscape")),
                      {}, 500);
    QCOMPARE(hits.size(), 1);
    QCOMPARE(hits.at(0).path, to);
    QCOMPARE(hits.at(0).title, QStringLiteral("a.mp4"));
    QCOMPARE(db.file(to)->folder, dir.filePath(QStringLiteral("b")));
    QVERIFY(!db.file(from).has_value());
  }

  // A folder renamed: what it holds keeps its posts, by the new paths.
  void movePathFollowsAFolder() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    const QString old_folder = dir.filePath(QStringLiteral("old"));
    const QString new_folder = dir.filePath(QStringLiteral("new"));
    QVERIFY(QDir().mkpath(old_folder + QStringLiteral("/in")));
    const QString inside = old_folder + QStringLiteral("/in/a.jpg");
    QVERIFY(writeFile(inside));
    QVERIFY(db.putPost(keptPost(inside, QStringLiteral("landscape"))));
    // A sibling whose name starts the same isn't inside it.
    const QString sibling = dir.filePath(QStringLiteral("older.jpg"));
    QVERIFY(writeFile(sibling));
    db.putFiles(
        {{sibling, owl::library::fileFacts(QUrl::fromLocalFile(sibling))}});
    QVERIFY(QDir().rename(old_folder, new_folder));
    db.movePath(old_folder, new_folder);
    const QString moved = new_folder + QStringLiteral("/in/a.jpg");
    QVERIFY(db.postOfFile(moved).has_value());
    QCOMPARE(db.file(moved)->folder, new_folder + QStringLiteral("/in"));
    QCOMPARE(found(db, QStringLiteral("landscape")), QStringList({moved}));
    QVERIFY(db.file(sibling).has_value());
    QCOMPARE(found(db, QStringLiteral("older")), QStringList({sibling}));
  }

  // A download's post is found at once, without waiting for a walk of its
  // folder (which may never walk it: a folder the user chose).
  void aPostIsSearchableAtOnce() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    const QString path = dir.filePath(QStringLiteral("clip.mp4"));
    QVERIFY(writeFile(path));
    QVERIFY(db.putPost(keptPost(path, QStringLiteral("landscape"))));
    const QList<owl::library::database::MediaDb::Candidate> hits =
        db.candidates(owl::library::search::SearchQuery::parse(
                          QStringLiteral("landscape")),
                      QStringLiteral("video"), 500);
    QCOMPARE(hits.size(), 1);
    QCOMPARE(hits.at(0).path, path);
    QCOMPARE(hits.at(0).title, QStringLiteral("clip.mp4"));
    QCOMPARE(hits.at(0).kind, QStringLiteral("video"));
    QCOMPARE(hits.at(0).size, QFileInfo(path).size());
    // Its tags inside the file are still to be read (tags_read stays empty).
    QVERIFY(!db.tagsReadAt(path).has_value());
  }

  // moveLater() writes away from the caller (the GUI thread), in order.
  void moveLaterFollowsInOrder() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    const QString a = dir.filePath(QStringLiteral("a.jpg"));
    const QString b = dir.filePath(QStringLiteral("b.jpg"));
    const QString c = dir.filePath(QStringLiteral("c.jpg"));
    QVERIFY(writeFile(a));
    QVERIFY(db.putPost(keptPost(a, QStringLiteral("landscape"))));
    QVERIFY(QFile::rename(a, c));
    db.moveLater(a, b);
    db.moveLater(b, c);
    QTRY_VERIFY(db.postOfFile(c).has_value());
    QVERIFY(!db.postOfFile(b).has_value());
  }

  // The same post downloaded again: one medium, the second's tags.
  void samePostTwiceIsOneMedia() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    {
      owl::library::database::MediaDb db(path);
      QVERIFY(db.putPost(
          keptPost(QStringLiteral("/m/a.jpg"), QStringLiteral("landscape"))));
      QVERIFY(db.putPost(
          keptPost(QStringLiteral("/m/a.jpg"), QStringLiteral("balcony"))));
      const std::optional<owl::library::database::MediaDb::KeptPost> kept =
          db.postOfFile(QStringLiteral("/m/a.jpg"));
      QVERIFY(kept.has_value());
      QVERIFY(kept->info.tags.contains(
          owl::library::post::PostTag{QString(), QStringLiteral("balcony")}));
      QVERIFY(!kept->info.tags.contains(
          owl::library::post::PostTag{QString(), QStringLiteral("landscape")}));
    }
    sqlite3* db = nullptr;
    sqlite3_open(path.toUtf8().constData(), &db);
    sqlite3_stmt* query = nullptr;
    sqlite3_prepare_v2(db, "SELECT COUNT(*) FROM media", -1, &query, nullptr);
    QCOMPARE(sqlite3_step(query), SQLITE_ROW);
    QCOMPARE(sqlite3_column_int(query, 0), 1);
    sqlite3_finalize(query);
    sqlite3_close(db);
  }

  // main()'s: the one made last; none once it is gone.
  void theInstanceIsTheLastMade() {
    QTemporaryDir dir;
    {
      owl::library::database::MediaDb db(
          dir.filePath(QStringLiteral("media.db")));
      QCOMPARE(owl::library::database::MediaDb::instance(), &db);
    }
    QCOMPARE(owl::library::database::MediaDb::instance(), nullptr);
  }
};

QTEST_GUILESS_MAIN(TestMediaDb)
#include "tst_mediadb.moc"
