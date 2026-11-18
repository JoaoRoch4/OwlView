// SPDX-License-Identifier: BSD-3-Clause

#include <sqlite3.h>

#include <QByteArray>
#include <QLatin1String>
#include <QList>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <thread>
#include <vector>

#include "entryorder.h"
#include "mediadb.h"

namespace {

FileFacts facts(qint64 size, qint64 modified, const QString& folder) {
  FileFacts kept;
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

}  // namespace

// The app's database (media.db): what the files say, for the drawer's
// sort, and room for the posts' tags.
class TestMediaDb : public QObject {
  Q_OBJECT

 private slots:
  void keepsWhatAFileSays() {
    QTemporaryDir dir;
    MediaDb db(dir.filePath(QStringLiteral("media.db")));
    QVERIFY(db.isOpen());
    db.putFiles(
        {{QStringLiteral("/m/a.mp4"), facts(10, 1000, QStringLiteral("/m"))}});
    const std::optional<FileFacts> kept = db.file(QStringLiteral("/m/a.mp4"));
    QVERIFY(kept.has_value());
    QCOMPARE(kept->size, 10);
    QCOMPARE(kept->modified, 1000);
    QCOMPARE(kept->folder, QStringLiteral("/m"));
    QVERIFY(!db.file(QStringLiteral("/m/none.mp4")).has_value());
  }

  // Written again: the new facts replace the old.
  void aFileWrittenAgainIsReplaced() {
    QTemporaryDir dir;
    MediaDb db(dir.filePath(QStringLiteral("media.db")));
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
      MediaDb db(path);
      db.putFiles({{QStringLiteral("/m/a.mp4"),
                    facts(10, 1000, QStringLiteral("/m"))}});
    }
    MediaDb db(path);
    QCOMPARE(db.file(QStringLiteral("/m/a.mp4"))->size, 10);
  }

  // The posts' tags (the Image Board Helper's downloads, a later step) have
  // their tables already, tied to a medium's id, not to its path (the
  // user's call: a file moved or renamed outside the app keeps its tags):
  // media (its path now, its origin, a site's post, and a fingerprint of
  // its content, which find it again), tags with their type, and which
  // medium has which. Version 1 of the schema.
  void theTagsHaveTheirTables() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("media.db"));
    {
      MediaDb db(path);
    }
    int version = 0;
    const QStringList tables = tablesOf(path, &version);
    for (const char* table : {"files", "media", "tags", "media_tags"}) {
      QVERIFY2(tables.contains(QLatin1String(table)),
               qPrintable(tables.join(u',')));
    }
    QCOMPARE(
        columnsOf(path, "media"),
        QStringList({QStringLiteral("id"), QStringLiteral("path"),
                     QStringLiteral("origin"), QStringLiteral("fingerprint")}));
    QCOMPARE(columnsOf(path, "media_tags"),
             QStringList({QStringLiteral("media"), QStringLiteral("tag")}));
    QCOMPARE(version, 1);
  }

  // The walks write from their thread, the sort from others: none lost.
  void writesFromSeveralThreads() {
    QTemporaryDir dir;
    MediaDb db(dir.filePath(QStringLiteral("media.db")));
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

  // main()'s: the one made last; none once it is gone.
  void theInstanceIsTheLastMade() {
    QTemporaryDir dir;
    {
      MediaDb db(dir.filePath(QStringLiteral("media.db")));
      QCOMPARE(MediaDb::instance(), &db);
    }
    QCOMPARE(MediaDb::instance(), nullptr);
  }
};

QTEST_GUILESS_MAIN(TestMediaDb)
#include "tst_mediadb.moc"
