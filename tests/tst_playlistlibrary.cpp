// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QSet>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>

#include "playlistlibrary.h"
#include "playlistmodel.h"

namespace {

QString dataPath(const QString& name) {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
         QLatin1Char('/') + name;
}

void writeData(const QString& name, const QByteArray& bytes) {
  QFile file(dataPath(name));
  QVERIFY(file.open(QIODevice::WriteOnly));
  QCOMPARE(file.write(bytes), bytes.size());
}

QUrl mediaUrl(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral("/m/") + QLatin1String(name));
}

}  // namespace

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
class TestPlaylistLibrary : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Every test starts with no saved state.
  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  }

  // The playlists window's ✓ (PlaylistsDialog): each playlist its own.
  void holdsAsksThePlaylistAtRow() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    const QUrl file = QUrl::fromLocalFile(QStringLiteral("/m/a.mp4"));
    library.at(0)->append({file});
    QVERIFY(library.holds(0, file));
    QVERIFY(!library.holds(1, file));
    QVERIFY(!library.holds(5, file));
  }

  void migratesTheSinglePlaylistJson() {
    writeData(
        QStringLiteral("playlist.json"),
        "{\"current\":1,\"entries\":["
        "{\"source\":\"file:///m/a.mp4\",\"duration\":5000},"
        "{\"source\":\"file:///m/b.mp4\",\"duration\":-1,\"title\":\"B\"}]}");
    owl::library::playlist::PlaylistLibrary library;
    QCOMPARE(library.count(), 1);
    owl::library::playlist::PlaylistModel* list = library.at(0);
    QVERIFY(list);
    QCOMPARE(list->title(), QStringLiteral("Playlist 1"));
    QCOMPARE(list->count(), 2);
    QCOMPARE(list->currentIndex(), 1);
    QCOMPARE(list->source(0), mediaUrl("a.mp4"));
    QCOMPARE(list->name(1), QStringLiteral("B"));
    QCOMPARE(library.shownIndex(), 0);
    QCOMPARE(library.playingIndex(), 0);
    // The old file goes only once the new one is on the disk.
    QVERIFY(QFile::exists(dataPath(QStringLiteral("playlists.json"))));
    QVERIFY(!QFile::exists(dataPath(QStringLiteral("playlist.json"))));
  }

  void interruptedMigrationKeepsTheNewFile() {
    {
      owl::library::playlist::PlaylistLibrary library;
      library.at(0)->append({mediaUrl("new.mp4")});
    }
    // As if the migration died between writing playlists.json and removing
    // playlist.json.
    writeData(
        QStringLiteral("playlist.json"),
        "{\"current\":0,\"entries\":[{\"source\":\"file:///m/old.mp4\"}]}");
    owl::library::playlist::PlaylistLibrary library;
    QCOMPARE(library.count(), 1);
    QCOMPARE(library.at(0)->count(), 1);
    QCOMPARE(library.at(0)->source(0), mediaUrl("new.mp4"));
    QVERIFY(!QFile::exists(dataPath(QStringLiteral("playlist.json"))));
  }

  void unreadableNewFileFallsBackToTheOldOne() {
    writeData(QStringLiteral("playlists.json"), "{not json");
    writeData(
        QStringLiteral("playlist.json"),
        "{\"current\":0,\"entries\":[{\"source\":\"file:///m/old.mp4\"}]}");
    owl::library::playlist::PlaylistLibrary library;
    QCOMPARE(library.at(0)->count(), 1);
    QCOMPARE(library.at(0)->source(0), mediaUrl("old.mp4"));
    QVERIFY(QFile::exists(dataPath(QStringLiteral("playlists.json.bad"))));
  }

  void createNamesTheSmallestFreeNumber() {
    owl::library::playlist::PlaylistLibrary library;  // "Playlist 1"
    QCOMPARE(library.create(), 1);
    QCOMPARE(library.create(), 2);
    QCOMPARE(library.at(2)->title(), QStringLiteral("Playlist 3"));
    QVERIFY(library.close(1));  // "Playlist 2"
    const int row = library.create();
    QCOMPARE(library.at(row)->title(), QStringLiteral("Playlist 2"));
  }

  void renameTrimsAndRefusesBlank() {
    owl::library::playlist::PlaylistLibrary library;
    QVERIFY(library.rename(0, QStringLiteral("  Anime  ")));
    QCOMPARE(library.at(0)->title(), QStringLiteral("Anime"));
    QVERIFY(!library.rename(0, QStringLiteral("   ")));
    QCOMPARE(library.at(0)->title(), QStringLiteral("Anime"));
    QVERIFY(!library.rename(5, QStringLiteral("Music")));
  }

  void closeRefusesTheLastOne() {
    owl::library::playlist::PlaylistLibrary library;
    QVERIFY(!library.close(0));
    QCOMPARE(library.count(), 1);
    QVERIFY(library.playing() != nullptr);
  }

  void closingThePlayingOneLeavesNothingPlaying() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    library.create();
    library.setPlaying(1);
    library.show(1);
    const QSignalSpy playing(
        &library, &owl::library::playlist::PlaylistLibrary::playingChanged);
    QVERIFY(library.close(1));
    QCOMPARE(library.playingIndex(), -1);
    QVERIFY(library.playing() == nullptr);
    QCOMPARE(playing.count(), 1);
    // The one that took its place is shown.
    QCOMPARE(library.shownIndex(), 1);
    QCOMPARE(library.shown()->title(), QStringLiteral("Playlist 3"));
  }

  void closingAnEarlierOneKeepsThePlayingOne() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    library.create();
    library.setPlaying(2);
    owl::library::playlist::PlaylistModel* const was = library.playing();
    const QSignalSpy playing(
        &library, &owl::library::playlist::PlaylistLibrary::playingChanged);
    QVERIFY(library.close(0));
    QCOMPARE(library.playingIndex(), 1);
    QCOMPARE(library.playing(), was);
    QCOMPARE(playing.count(), 0);
  }

  // The home screen plays a file where it already is (PlayerSession's
  // playSource): the playlist that plays first, then the one on show.
  void locatePrefersThePlayingThenTheShown() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    library.create();
    library.at(0)->append({mediaUrl("a.mp4")});
    library.at(1)->append({mediaUrl("b.mp4"), mediaUrl("a.mp4")});
    library.at(2)->append({mediaUrl("a.mp4")});
    library.setPlaying(1);
    library.show(2);
    owl::library::playlist::PlaylistLibrary::Place place =
        library.locate(mediaUrl("a.mp4"));
    QCOMPARE(place.playlist, 1);
    QCOMPARE(place.row, 1);

    library.setPlaying(-1);
    place = library.locate(mediaUrl("a.mp4"));
    QCOMPARE(place.playlist, 2);
    QCOMPARE(place.row, 0);

    // Neither holds it: the first that does.
    library.setPlaying(1);
    library.show(1);
    QCOMPARE(library.locate(mediaUrl("c.mp4")).playlist, -1);
    library.at(2)->append({mediaUrl("c.mp4")});
    QCOMPARE(library.locate(mediaUrl("c.mp4")).playlist, 2);
    QCOMPARE(library.locate(mediaUrl("c.mp4")).row, 1);
  }

  void savesAndRestoresEverything() {
    {
      owl::library::playlist::PlaylistLibrary library;
      library.at(0)->append({mediaUrl("a.mp4"), mediaUrl("b.mp4")});
      library.at(0)->setCurrentIndex(1);
      const int second = library.create();
      library.at(second)->append({mediaUrl("c.mp3")});
      library.at(second)->setTitle(QStringLiteral("Music"));
      library.show(second);
      library.setPlaying(second);
    }
    owl::library::playlist::PlaylistLibrary library;
    QCOMPARE(library.count(), 2);
    QCOMPARE(library.at(0)->title(), QStringLiteral("Playlist 1"));
    QCOMPARE(library.at(0)->count(), 2);
    QCOMPARE(library.at(0)->currentIndex(), 1);
    QCOMPARE(library.at(1)->title(), QStringLiteral("Music"));
    QCOMPARE(library.at(1)->source(0), mediaUrl("c.mp3"));
    QCOMPARE(library.shownIndex(), 1);
    QCOMPARE(library.playingIndex(), 1);
  }

  void unreadableFileIsSetAside() {
    writeData(QStringLiteral("playlists.json"), "{not json");
    owl::library::playlist::PlaylistLibrary library;
    QVERIFY(QFile::exists(dataPath(QStringLiteral("playlists.json.bad"))));
    QCOMPARE(library.count(), 1);
    QCOMPARE(library.at(0)->title(), QStringLiteral("Playlist 1"));
    QCOMPARE(library.at(0)->count(), 0);
  }

  void filesAreFollowedInEveryPlaylist() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    library.at(0)->append({mediaUrl("x/a.mp4"), mediaUrl("b.mp4")});
    library.at(1)->append({mediaUrl("x/a.mp4")});
    QVERIFY(library.containsAnywhere(mediaUrl("x/a.mp4")));
    library.relocateAll(QUrl::fromLocalFile(QStringLiteral("/m/x")),
                        QUrl::fromLocalFile(QStringLiteral("/m/y")));
    QCOMPARE(library.at(0)->source(0), mediaUrl("y/a.mp4"));
    QCOMPARE(library.at(1)->source(0), mediaUrl("y/a.mp4"));
    QVERIFY(!library.containsAnywhere(mediaUrl("x/a.mp4")));
    library.removeAll(mediaUrl("y/a.mp4"));
    QCOMPARE(library.at(0)->count(), 1);
    QCOMPARE(library.at(1)->count(), 0);
  }

  void entriesRemovedComesFromAnyPlaylistAndFromClosing() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    library.at(1)->append({mediaUrl("a.mp4"), mediaUrl("b.mp4")});
    QCOMPARE(library.allSources(),
             (QSet<QUrl>{mediaUrl("a.mp4"), mediaUrl("b.mp4")}));
    const QSignalSpy removed(
        &library, &owl::library::playlist::PlaylistLibrary::entriesRemoved);
    library.at(1)->remove(0);  // Not the one playing.
    QCOMPARE(removed.count(), 1);
    QVERIFY(library.close(1));
    QCOMPARE(removed.count(), 2);
    QVERIFY(library.allSources().isEmpty());
  }

  void rowsDescribeEachPlaylist() {
    owl::library::playlist::PlaylistLibrary library;
    library.at(0)->append({mediaUrl("a.mp4")});
    library.at(0)->describe(mediaUrl("a.mp4"), QString(), 90'000, QUrl());
    const QModelIndex row = library.index(0);
    QCOMPARE(
        row.data(owl::library::playlist::PlaylistLibrary::kNameRole).toString(),
        QStringLiteral("Playlist 1"));
    QCOMPARE(
        row.data(owl::library::playlist::PlaylistLibrary::kCountRole).toInt(),
        1);
    QCOMPARE(row.data(owl::library::playlist::PlaylistLibrary::kDurationRole)
                 .toLongLong(),
             90'000);
    QVERIFY(row.data(owl::library::playlist::PlaylistLibrary::kIsPlayingRole)
                .toBool());
  }
};

QTEST_MAIN(TestPlaylistLibrary)
#include "tst_playlistlibrary.moc"
