// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QList>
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

QUrl mediaUrl(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral("/m/") + QLatin1String(name));
}

QString key(const char* name) {
  return owl::library::home::PositionBook::keyOf(mediaUrl(name));
}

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
    const owl::library::home::PositionBook book;
    QCOMPARE(book.at(key("a.mp4")), 61'000);
    QCOMPARE(book.at(key("b.mp4")), 0);
    // No time was kept then: it reads as 0, the oldest.
    const QList<owl::library::home::Resumable> resumable = book.resumable(10);
    QCOMPARE(resumable.size(), 1);
    QCOMPARE(resumable.at(0).source, mediaUrl("a.mp4"));
    QCOMPARE(resumable.at(0).position_ms, 61'000);
    QCOMPARE(resumable.at(0).at, 0);
    QCOMPARE(resumable.at(0).duration_ms, 0);
  }

  // Written again in the new format, the old file's positions stay.
  void theOldFormatIsWrittenAnewNotSetAside() {
    {
      QFile file(dataPath(QStringLiteral("positions.json")));
      QVERIFY(file.open(QIODevice::WriteOnly));
      file.write("{\"file:///m/a.mp4\":61000}");
    }
    {
      owl::library::home::PositionBook book;
      book.setClockForTesting([] { return qint64{500}; });
      book.note(key("b.mp4"), 50'000, kLength);
    }
    QVERIFY(!QFile::exists(dataPath(QStringLiteral("positions.json.bad"))));
    const owl::library::home::PositionBook book;
    QCOMPARE(book.at(key("a.mp4")), 61'000);
    QCOMPARE(book.at(key("b.mp4")), 50'000);
    QCOMPARE(book.resumable(1).at(0).at, 500);
  }

  // Opened and closed with no change, the old file's positions are on the
  // disk anew, in positions.bin; the old positions.json stays as it was.
  void theOldFormatAloneIsRewritten() {
    const QString path = dataPath(QStringLiteral("positions.json"));
    const QByteArray old = "{\"file:///m/a.mp4\":61000}";
    {
      QFile file(path);
      QVERIFY(file.open(QIODevice::WriteOnly));
      file.write(old);
    }
    {
      const owl::library::home::PositionBook book;
    }
    QVERIFY(QFile::exists(dataPath(QStringLiteral("positions.bin"))));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), old);
    const owl::library::home::PositionBook again;
    QCOMPARE(again.at(key("a.mp4")), 61'000);
    QVERIFY(!QFile::exists(path + QStringLiteral(".bad")));
  }

  void unreadableFileIsSetAside() {
    {
      QFile file(dataPath(QStringLiteral("positions.bin")));
      QVERIFY(file.open(QIODevice::WriteOnly));
      file.write("[not msgpack");
    }
    const owl::library::home::PositionBook book;
    QCOMPARE(book.resumable(10).size(), 0);
    QVERIFY(QFile::exists(dataPath(QStringLiteral("positions.bin.bad"))));
  }

  void resumableIsNewestFirst() {
    owl::library::home::PositionBook book;
    qint64 now = 100;
    book.setClockForTesting([&now] { return now; });
    book.note(key("a.mp4"), 50'000, kLength);
    now = 300;
    book.note(key("b.mp4"), 60'000, kLength);
    now = 200;
    book.note(key("c.mp4"), 70'000, kLength);
    const QList<owl::library::home::Resumable> resumable = book.resumable(10);
    QCOMPARE(resumable.size(), 3);
    QCOMPARE(resumable.at(0).source, mediaUrl("b.mp4"));
    QCOMPARE(resumable.at(1).source, mediaUrl("c.mp4"));
    QCOMPARE(resumable.at(2).source, mediaUrl("a.mp4"));
    QCOMPARE(resumable.at(0).at, 300);
    QCOMPARE(resumable.at(0).duration_ms, kLength);
  }

  void resumableHonoursTheLimit() {
    owl::library::home::PositionBook book;
    qint64 now = 0;
    book.setClockForTesting([&now] { return now; });
    for (int i = 0; i < 30; ++i) {
      now = i;
      book.note(owl::library::home::PositionBook::keyOf(
                    QUrl::fromLocalFile(QStringLiteral("/m/%1.mp4").arg(i))),
                50'000, kLength);
    }
    const QList<owl::library::home::Resumable> resumable = book.resumable(20);
    QCOMPARE(resumable.size(), 20);
    QCOMPARE(resumable.at(0).at, 29);  // The newest kept.
    QCOMPARE(resumable.at(19).at, 10);
  }

  // The time and the length survive a restart and a rename.
  void timeAndLengthAreKept() {
    {
      owl::library::home::PositionBook book;
      qint64 now = 1234;
      book.setClockForTesting([&now] { return now; });
      book.note(key("x/a.mp4"), 50'000, kLength);
      now = 9999;  // A move that stamped the time again would show it.
      book.move(QUrl::fromLocalFile(QStringLiteral("/m/x")),
                QUrl::fromLocalFile(QStringLiteral("/m/y")));
    }
    const owl::library::home::PositionBook book;
    const QList<owl::library::home::Resumable> resumable = book.resumable(10);
    QCOMPARE(resumable.size(), 1);
    QCOMPARE(resumable.at(0).source, mediaUrl("y/a.mp4"));
    QCOMPARE(resumable.at(0).position_ms, 50'000);
    QCOMPARE(resumable.at(0).at, 1234);
    QCOMPARE(resumable.at(0).duration_ms, kLength);
  }

  void notesOnlyBetweenTheStartAndTheEnd() {
    owl::library::home::PositionBook book;
    book.note(key("a.mp4"), 2'000, kLength);  // The first 3 s: the start.
    QCOMPARE(book.at(key("a.mp4")), 0);
    book.note(key("a.mp4"), 50'000, kLength);
    QCOMPARE(book.at(key("a.mp4")), 50'000);
    book.note(key("a.mp4"), kLength - 4'000, kLength);  // The last 5 s.
    QCOMPARE(book.at(key("a.mp4")), 0);
  }

  // The update seeds the history in this order (seedsFrom).
  void notedAtIsWhenItWasNoted() {
    owl::library::home::PositionBook book;
    book.setClockForTesting([] { return qint64{123}; });
    book.note(owl::library::home::PositionBook::keyOf(mediaUrl("a.mp4")),
              60'000, 600'000);
    QCOMPARE(book.notedAt(
                 owl::library::home::PositionBook::keyOf(mediaUrl("a.mp4"))),
             123);
    QCOMPARE(book.notedAt(
                 owl::library::home::PositionBook::keyOf(mediaUrl("b.mp4"))),
             0);
  }

  void savesAndRestores() {
    {
      owl::library::home::PositionBook book;
      book.note(key("a.mp4"), 50'000, kLength);
    }
    const owl::library::home::PositionBook book;
    QCOMPARE(book.at(key("a.mp4")), 50'000);
  }

  void renamingAFileMovesItInEveryPlaylist() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    library.at(0)->append({mediaUrl("x/a.mp4")});
    library.at(1)->append({mediaUrl("x/a.mp4")});
    owl::library::home::PositionBook book;
    book.note(key("x/a.mp4"), 50'000, kLength);

    const QUrl from = QUrl::fromLocalFile(QStringLiteral("/m/x"));
    const QUrl to = QUrl::fromLocalFile(QStringLiteral("/m/y"));
    library.relocateAll(from, to);
    book.move(from, to);

    QCOMPARE(library.at(0)->source(0), mediaUrl("y/a.mp4"));
    QCOMPARE(library.at(1)->source(0), mediaUrl("y/a.mp4"));
    QCOMPARE(book.at(key("y/a.mp4")), 50'000);
    QCOMPARE(book.at(key("x/a.mp4")), 0);
  }

  void removingFromOnePlaylistKeepsThePositionIfAnotherHasIt() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    library.at(0)->append({mediaUrl("a.mp4"), mediaUrl("b.mp4")});
    library.at(1)->append({mediaUrl("a.mp4")});
    owl::library::home::PositionBook book;
    book.note(key("a.mp4"), 50'000, kLength);
    book.note(key("b.mp4"), 70'000, kLength);

    library.at(0)->remove(0);  // a.mp4, still in the second playlist.
    library.at(0)->remove(0);  // b.mp4, in none.
    book.forgetAllBut(library.allSources());

    QCOMPARE(book.at(key("a.mp4")), 50'000);
    QCOMPARE(book.at(key("b.mp4")), 0);
  }

  void deletingAFileForgetsItEverywhere() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    library.at(0)->append({mediaUrl("a.mp4")});
    library.at(1)->append({mediaUrl("a.mp4")});
    owl::library::home::PositionBook book;
    book.note(key("a.mp4"), 50'000, kLength);

    library.removeAll(mediaUrl("a.mp4"));
    book.forgetAllBut(library.allSources());

    QCOMPARE(library.at(0)->count(), 0);
    QCOMPARE(library.at(1)->count(), 0);
    QCOMPARE(book.at(key("a.mp4")), 0);
  }
};

QTEST_MAIN(TestPositionBook)
#include "tst_positionbook.moc"
