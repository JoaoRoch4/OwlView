// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>

#include "playlistlibrary.h"
#include "playlistmodel.h"
#include "positionbook.h"

namespace {

QString dataPath(const QString& name) {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
         QLatin1Char('/') + name;
}

QUrl media(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral("/m/") + QLatin1String(name));
}

QString key(const char* name) { return PositionBook::keyOf(media(name)); }

constexpr qint64 kLength = 600'000;  // A 10 min video.

}  // namespace

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
class TestPositionBook : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  }

  // The file as the app wrote it before 2026-10-24: the same positions.
  void readsThePositionsJsonOfBefore() {
    QFile file(dataPath(QStringLiteral("positions.json")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("{\"file:///m/a.mp4\":61000}");
    file.close();
    const PositionBook book;
    QCOMPARE(book.at(key("a.mp4")), 61'000);
    QCOMPARE(book.at(key("b.mp4")), 0);
  }

  void notesOnlyBetweenTheStartAndTheEnd() {
    PositionBook book;
    book.note(key("a.mp4"), 2'000, kLength);  // The first 3 s: the start.
    QCOMPARE(book.at(key("a.mp4")), 0);
    book.note(key("a.mp4"), 50'000, kLength);
    QCOMPARE(book.at(key("a.mp4")), 50'000);
    book.note(key("a.mp4"), kLength - 4'000, kLength);  // The last 5 s.
    QCOMPARE(book.at(key("a.mp4")), 0);
  }

  void savesAndRestores() {
    {
      PositionBook book;
      book.note(key("a.mp4"), 50'000, kLength);
    }
    const PositionBook book;
    QCOMPARE(book.at(key("a.mp4")), 50'000);
  }

  void renamingAFileMovesItInEveryPlaylist() {
    PlaylistLibrary library;
    library.create();
    library.at(0)->append({media("x/a.mp4")});
    library.at(1)->append({media("x/a.mp4")});
    PositionBook book;
    book.note(key("x/a.mp4"), 50'000, kLength);

    const QUrl from = QUrl::fromLocalFile(QStringLiteral("/m/x"));
    const QUrl to = QUrl::fromLocalFile(QStringLiteral("/m/y"));
    library.relocateAll(from, to);
    book.move(from, to);

    QCOMPARE(library.at(0)->source(0), media("y/a.mp4"));
    QCOMPARE(library.at(1)->source(0), media("y/a.mp4"));
    QCOMPARE(book.at(key("y/a.mp4")), 50'000);
    QCOMPARE(book.at(key("x/a.mp4")), 0);
  }

  void removingFromOnePlaylistKeepsThePositionIfAnotherHasIt() {
    PlaylistLibrary library;
    library.create();
    library.at(0)->append({media("a.mp4"), media("b.mp4")});
    library.at(1)->append({media("a.mp4")});
    PositionBook book;
    book.note(key("a.mp4"), 50'000, kLength);
    book.note(key("b.mp4"), 70'000, kLength);

    library.at(0)->remove(0);  // a.mp4, still in the second playlist.
    library.at(0)->remove(0);  // b.mp4, in none.
    book.forgetAllBut(library.allSources());

    QCOMPARE(book.at(key("a.mp4")), 50'000);
    QCOMPARE(book.at(key("b.mp4")), 0);
  }

  void deletingAFileForgetsItEverywhere() {
    PlaylistLibrary library;
    library.create();
    library.at(0)->append({media("a.mp4")});
    library.at(1)->append({media("a.mp4")});
    PositionBook book;
    book.note(key("a.mp4"), 50'000, kLength);

    library.removeAll(media("a.mp4"));
    book.forgetAllBut(library.allSources());

    QCOMPARE(library.at(0)->count(), 0);
    QCOMPARE(library.at(1)->count(), 0);
    QCOMPARE(book.at(key("a.mp4")), 0);
  }
};

QTEST_MAIN(TestPositionBook)
#include "tst_positionbook.moc"
