// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "historylist.h"
#include "mediadb.h"
#include "medialists.h"
#include "onlinelist.h"
#include "playlistlibrary.h"
#include "playlistmodel.h"
#include "positionbook.h"
#include "snapshotqueue.h"
#include "tabs.h"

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

QString keyOf(const char* name) {
  return owl::library::home::PositionBook::keyOf(mediaUrl(name));
}

// MediaLists as Main.qml makes it: its parts set, then completed.
void complete(owl::library::MediaLists& lists,
              owl::library::playlist::PlaylistLibrary* library,
              owl::library::home::PositionBook* positions = nullptr) {
  lists.classBegin();
  lists.setLibrary(library);
  lists.setPositions(positions);
  lists.componentComplete();
}

}  // namespace

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
class TestMediaLists : public QObject {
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

  void recordFeedsBothListsByTheirRules() {
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    lists.record(mediaUrl("a.mp4"), {});
    lists.record(QUrl(QStringLiteral("https://x.test/v")),
                 QStringLiteral("rule34 7"));
    QCOMPARE(lists.history()->count(), 2);
    QCOMPARE(lists.online()->count(), 1);
    QCOMPARE(lists.online()->name(0), QStringLiteral("rule34 7"));
  }

  // Review focus 2: positions go only with what no list holds, the history
  // included.
  void aFileOnlyInHistoryKeepsItsPosition() {
    owl::library::home::PositionBook positions;
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library, &positions);
    lists.record(mediaUrl("a.mp4"), {});
    positions.note(keyOf("a.mp4"), 60'000, 600'000);
    positions.note(keyOf("gone.mp4"), 30'000, 600'000);  // In no list.
    library.at(0)->append({mediaUrl("b.mp4")});
    library.at(0)->remove(0);  // A row left a list: forgetAllBut runs.
    QCOMPARE(positions.at(keyOf("a.mp4")), 60'000);
    QCOMPARE(positions.at(keyOf("gone.mp4")), 0);
  }

  // Playing an entry of the history again moves it to the top; its saved
  // position must not go with the move.
  void replayingFromHistoryKeepsItsPosition() {
    owl::library::home::PositionBook positions;
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library, &positions);
    lists.record(mediaUrl("a.mp4"), {});
    lists.record(mediaUrl("b.mp4"), {});
    positions.note(keyOf("a.mp4"), 60'000, 600'000);
    lists.record(mediaUrl("a.mp4"), {});  // To the top again.
    QCOMPARE(lists.history()->source(0), mediaUrl("a.mp4"));
    QCOMPARE(positions.at(keyOf("a.mp4")), 60'000);
  }

  void theQueueKeepsItsPositionsToo() {
    owl::library::home::PositionBook positions;
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library, &positions);
    owl::library::playlist::SnapshotQueue queue(
        {mediaUrl("ep1.mp4"), mediaUrl("ep2.mp4")}, 0);
    lists.setQueue(&queue);
    positions.note(keyOf("ep2.mp4"), 60'000, 600'000);
    lists.history()->record(mediaUrl("x.mp4"), {});
    lists.history()->remove(0);
    QCOMPARE(positions.at(keyOf("ep2.mp4")), 60'000);
  }

  void renamesReachEveryList() {
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    const QUrl file = QUrl::fromLocalFile(QStringLiteral("/m/Movies/a.mp4"));
    const QUrl moved = QUrl::fromLocalFile(QStringLiteral("/m/Films/a.mp4"));
    lists.record(file, {});
    library.at(0)->append({file});
    owl::library::playlist::SnapshotQueue queue({file}, 0);
    lists.setQueue(&queue);
    lists.relocateAll(QUrl::fromLocalFile(QStringLiteral("/m/Movies")),
                      QUrl::fromLocalFile(QStringLiteral("/m/Films")));
    QCOMPARE(lists.history()->source(0), moved);
    QCOMPARE(library.at(0)->source(0), moved);
    QCOMPARE(queue.source(0), moved);
    lists.removeAll(QUrl::fromLocalFile(QStringLiteral("/m/Films")));
    QCOMPARE(lists.history()->count(), 0);
    QCOMPARE(library.at(0)->count(), 0);
    QCOMPARE(queue.count(), 0);
  }

  // A move the lists follow reaches the database too (the 1080p copy that
  // takes the original's place, a rename): the post's tags stay searchable
  // at the new path.
  void movesReachTheDatabase() {
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    const QString from = dir.filePath(QStringLiteral("a.webm"));
    const QString to = dir.filePath(QStringLiteral("a.mp4"));
    QFile file(from);
    QVERIFY(file.open(QIODevice::WriteOnly) && file.write("data") == 4);
    file.close();
    owl::library::post::PostInfo info;
    info.post = QUrl(
        QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=1"));
    info.tags = {{QString(), QStringLiteral("landscape")}};
    QVERIFY(db.putPost({from, QStringLiteral("ab"), info}));
    QVERIFY(QFile::rename(from, to));
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    lists.relocateAll(QUrl::fromLocalFile(from), QUrl::fromLocalFile(to));
    QTRY_VERIFY(db.postOfFile(to).has_value());
    QVERIFY(!db.postOfFile(from).has_value());
    // A link isn't a file: nothing to move.
    lists.relocateAll(QUrl(QStringLiteral("https://x.test/v")),
                      QUrl(QStringLiteral("https://x.test/w")));
  }

  // Review focus 1: the update seeds the history and the online list from
  // today's tabs once, and the tabs stay.
  void seedsOnceFromOldTabs() {
    writeData(QStringLiteral("playlists.json"),
              "{\"shown\":0,\"playing\":0,\"playlists\":[{\"name\":"
              "\"Playlist 1\",\"current\":0,\"entries\":["
              "{\"source\":\"file:///m/a.mp4\"},"
              "{\"source\":\"https://x.test/v\"}]}]}");
    {
      owl::library::playlist::PlaylistLibrary library;
      owl::library::MediaLists lists;
      complete(lists, &library);
      QCOMPARE(lists.history()->count(), 2);
      QCOMPARE(lists.online()->count(), 1);
      QCOMPARE(library.at(0)->count(), 2);
    }
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    QCOMPARE(lists.history()->count(), 2);  // Not twice.
  }

  void seedsInPositionOrder() {
    writeData(QStringLiteral("playlists.json"),
              "{\"playlists\":[{\"entries\":["
              "{\"source\":\"file:///m/a.mp4\"},"
              "{\"source\":\"file:///m/b.mp4\"}]}]}");
    owl::library::home::PositionBook positions;
    positions.setClockForTesting([] { return qint64{500}; });
    positions.note(keyOf("b.mp4"), 60'000, 600'000);
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library, &positions);
    QCOMPARE(lists.history()->source(0), mediaUrl("b.mp4"));
  }

  // With no queue.json (the update), the playlist that played goes on.
  void theOldPlayingPlaylistIsTheSavedQueue() {
    writeData(QStringLiteral("playlists.json"),
              "{\"shown\":0,\"playing\":1,\"playlists\":["
              "{\"name\":\"A\",\"entries\":[{\"source\":\"file:///m/a.mp4\"}]},"
              "{\"name\":\"B\",\"current\":0,\"entries\":["
              "{\"source\":\"file:///m/b.mp4\"}]}]}");
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    QCOMPARE(lists.savedQueue(),
             static_cast<owl::library::playlist::PlayQueue*>(library.at(1)));
  }

  void aFrozenQueueComesBack() {
    {
      owl::library::playlist::PlaylistLibrary library;
      owl::library::MediaLists lists;
      complete(lists, &library);
      owl::library::playlist::SnapshotQueue queue(
          {mediaUrl("ep1.mp4"), mediaUrl("ep2.mp4")}, 1);
      lists.setQueue(&queue);
      lists.flushForTesting();
    }
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    owl::library::playlist::PlayQueue* queue = lists.savedQueue();
    QVERIFY(qobject_cast<owl::library::playlist::SnapshotQueue*>(queue));
    QCOMPARE(queue->count(), 2);
    QCOMPARE(queue->currentIndex(), 1);
  }

  void aPlaylistQueueComesBackAsThatPlaylist() {
    {
      owl::library::playlist::PlaylistLibrary library;
      library.create();
      owl::library::MediaLists lists;
      complete(lists, &library);
      lists.setQueue(library.at(1));
      lists.flushForTesting();
    }
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    QCOMPARE(lists.savedQueue(),
             static_cast<owl::library::playlist::PlayQueue*>(library.at(1)));
  }

  void theDrawerShowsATab() {
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    QSignalSpy shown(&lists, &owl::library::MediaLists::shownChanged);
    lists.showTab(QStringLiteral("history"));
    QCOMPARE(lists.shownList(),
             static_cast<owl::library::MediaList*>(lists.history()));
    lists.showTab(QStringLiteral("online"));
    QCOMPARE(lists.shownList(),
             static_cast<owl::library::MediaList*>(lists.online()));
    lists.showTab(QStringLiteral("0"));
    QCOMPARE(lists.shownList(),
             static_cast<owl::library::MediaList*>(library.at(0)));
    QCOMPARE(lists.shownTab(), QStringLiteral("0"));
    QCOMPARE(shown.count(), 3);
  }

  // Closing a playlist before the one on show moves it: its tab follows.
  void theShownTabFollowsAClose() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    library.create();
    owl::library::MediaLists lists;
    complete(lists, &library);
    lists.showTab(QStringLiteral("2"));
    owl::library::playlist::PlaylistModel* shown = library.at(2);
    QVERIFY(library.close(0));
    QCOMPARE(lists.shownTab(), QStringLiteral("1"));
    QCOMPARE(lists.shownList(), static_cast<owl::library::MediaList*>(shown));
  }

  // The drawer's chips are Tabs (the user's requests of 2026-11-23/24:
  // "cria a classe mãe tabs para todas as abas", "faz o MediaLists derivar
  // de Tabs"): History, Online, Device, then a tab per playlist with its
  // name and count; current is the tab on show.
  void theListsAreTabs() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    owl::library::MediaLists lists;
    complete(lists, &library);
    owl::presentation::ui::Tabs& tabs = lists;
    QStringList keys;
    for (const owl::presentation::ui::TabEntry& entry : tabs.entries())
      keys.append(entry.key);
    QCOMPARE(keys,
             QStringList({QStringLiteral("history"), QStringLiteral("online"),
                          QStringLiteral("device"), QStringLiteral("0"),
                          QStringLiteral("1")}));
    QCOMPARE(tabs.entries().at(0).icon, QStringLiteral("history"));
    QCOMPARE(tabs.entries().at(1).icon, QStringLiteral("globe"));
    QCOMPARE(tabs.entries().at(2).icon, QStringLiteral("smartphone"));
    QCOMPARE(tabs.entries().at(3).title,
             library
                 .data(library.index(0),
                       owl::library::playlist::PlaylistLibrary::kNameRole)
                 .toString());
    QCOMPARE(tabs.first(), QStringLiteral("history"));
    // A playlist made, renamed, filled: its tab follows.
    QSignalSpy entries(&tabs, &owl::presentation::ui::Tabs::entriesChanged);
    library.create();
    QCOMPARE(tabs.entries().size(), 6);
    QVERIFY(library.rename(2, QStringLiteral("Clips")));
    QTRY_COMPARE(tabs.entries().at(5).title, QStringLiteral("Clips"));
    library.at(2)->append({QUrl(QStringLiteral("file:///m/a.mp4"))});
    QTRY_COMPARE(tabs.entries().at(5).count, 1);
    QVERIFY(entries.count() >= 3);
  }

  // A tap opens a tab as showTab() does; on the one on show it says
  // reselected (its list back to the top) and shows nothing new.
  void aTapShowsOrReselects() {
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    lists.showTab(QStringLiteral("history"));
    QSignalSpy shown(&lists, &owl::library::MediaLists::shownChanged);
    QSignalSpy reselected(&lists, &owl::presentation::ui::Tabs::reselected);
    lists.tap(QStringLiteral("0"));
    QCOMPARE(lists.shownTab(), QStringLiteral("0"));
    QCOMPARE(lists.current(), QStringLiteral("0"));
    QCOMPARE(lists.shownList(),
             static_cast<owl::library::MediaList*>(library.at(0)));
    QCOMPARE(shown.count(), 1);
    lists.tap(QStringLiteral("0"));
    QCOMPARE(reselected.count(), 1);
    QCOMPARE(shown.count(), 1);
    // current as a property (Back's way back) is showTab.
    lists.setCurrent(QStringLiteral("online"));
    QCOMPARE(lists.shownList(),
             static_cast<owl::library::MediaList*>(lists.online()));
    QCOMPARE(QSettings().value(QStringLiteral("drawer/tab")).toString(),
             QStringLiteral("online"));
  }

  // Closing a playlist before the one on show never passes through the
  // history on the way: one change, to the playlist's new row.
  void aCloseMovesTheTabInOneStep() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    library.create();
    owl::library::MediaLists lists;
    complete(lists, &library);
    lists.showTab(QStringLiteral("2"));
    QStringList seen;
    connect(&lists, &owl::presentation::ui::Tabs::currentChanged, this,
            [&] { seen.append(lists.current()); });
    QVERIFY(library.close(0));
    QCOMPARE(seen, QStringList({QStringLiteral("1")}));
  }

  // "Add file" and a folder's + go to the playlist on show, else the first.
  void addTargetIsTheShownPlaylistElseTheFirst() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    owl::library::MediaLists lists;
    complete(lists, &library);
    lists.showTab(QStringLiteral("online"));  // Whatever the last run kept.
    QSignalSpy changed(&lists, &owl::library::MediaLists::addTargetChanged);
    lists.showTab(QStringLiteral("1"));
    QCOMPARE(lists.addTarget(), library.at(1));
    lists.showTab(QStringLiteral("history"));
    QCOMPARE(lists.addTarget(), library.at(0));
    QCOMPARE(changed.count(), 2);
  }

  // "📱 Device": the device's videos, a list as the others.
  void theDeviceTabShowsTheDeviceList() {
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    lists.showTab(QStringLiteral("device"));
    QCOMPARE(lists.shownTab(), QStringLiteral("device"));
    QCOMPARE(lists.shownList(),
             static_cast<owl::library::MediaList*>(lists.device()));
    QVERIFY(lists.all().contains(lists.device()));
  }

  // The update of 2026-11-16 (the user's request): until 2026-11-15 all
  // that played went into the playlist on show, so "Playlist 1" was the
  // history twice over. What the history holds leaves the playlists, once;
  // what is added by hand later stays.
  void playedVideosLeaveThePlaylistsOnce() {
    const QString key = QStringLiteral("lists/playedLeftPlaylists");
    QSettings().remove(key);
    {  // Before the update: played, and in the playlist.
      owl::library::playlist::PlaylistLibrary library;
      owl::library::MediaLists lists;
      complete(lists, &library);
      lists.record(mediaUrl("a.mp4"), {});
      library.at(0)->append({mediaUrl("a.mp4"), mediaUrl("b.mp4")});
    }
    QSettings().remove(key);  // The update not done yet.
    {
      owl::library::playlist::PlaylistLibrary library;
      owl::library::MediaLists lists;
      complete(lists, &library);
      QCOMPARE(library.at(0)->count(), 1);
      QCOMPARE(library.at(0)->source(0), mediaUrl("b.mp4"));
      QCOMPARE(lists.history()->indexOf(mediaUrl("a.mp4")), 0);
      library.at(0)->append({mediaUrl("a.mp4")});  // By hand.
    }
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    QCOMPARE(library.at(0)->count(), 2);
  }

  // A link downloaded (the user's report of 2026-11-16: it didn't show in
  // Online): into the online list, not the history, which is what played;
  // named once yt-dlp names it.
  void aDownloadedLinkGoesOnline() {
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    const QUrl link(QStringLiteral("https://x.test/v"));
    lists.recordLink(link);
    QCOMPARE(lists.online()->count(), 1);
    QCOMPARE(lists.history()->count(), 0);
    lists.nameLink(link, QStringLiteral("Me at the zoo"));
    QCOMPARE(lists.online()->name(0), QStringLiteral("Me at the zoo"));
  }

  void nameForLooksEverywhere() {
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    const QUrl link(QStringLiteral("https://x.test/v"));
    lists.record(link, QStringLiteral("T"));
    QCOMPARE(lists.nameFor(link), QStringLiteral("T"));
    QCOMPARE(lists.nameFor(mediaUrl("z.mp4")), QStringLiteral("z.mp4"));
  }
};

QTEST_MAIN(TestMediaLists)
#include "tst_medialists.moc"
