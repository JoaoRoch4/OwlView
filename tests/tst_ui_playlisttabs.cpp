// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QSize>
#include <QStandardPaths>
#include <QTest>
#include <QVariant>

#include "medialists.h"
#include "playlistlibrary.h"
#include "uiharness.h"

namespace {

// MediaLists as Main.qml makes it: its library set, then completed.
void complete(MediaLists& lists, PlaylistLibrary* library) {
  lists.classBegin();
  lists.setLibrary(library);
  lists.componentComplete();
}

}  // namespace

// The playlist drawer's tabs (PlaylistTabs.qml) as the finger uses them: the
// first screen test, which also proves the harness. The chips are tab0
// (History), tab1 (Online), then tab2… for the playlists.
class TestUiPlaylistTabs : public QObject {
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

  void historyAndOnlineComeFirst() {
    PlaylistLibrary library;
    MediaLists lists;
    complete(lists, &library);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("PlaylistTabs"),
                    {{QStringLiteral("lists"), QVariant::fromValue(&lists)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("tab2")));
    QCOMPARE(ui.find(QStringLiteral("tab0"))->property("label").toString(),
             QStringLiteral("🕘 History"));
    QCOMPARE(ui.find(QStringLiteral("tab1"))->property("label").toString(),
             QStringLiteral("🌐 Online"));
    ui.tap(ui.find(QStringLiteral("tab1")));
    QTRY_COMPARE(lists.shownTab(), QStringLiteral("online"));
    ui.tap(ui.find(QStringLiteral("tab0")));
    QTRY_COMPARE(lists.shownTab(), QStringLiteral("history"));
    // Neither closes.
    QVERIFY(!UiHarness::inside(ui.find(QStringLiteral("tab0")),
                               QStringLiteral("tabClose")));
  }

  void tappingAChipShowsIt() {
    PlaylistLibrary library;
    library.create();
    MediaLists lists;
    complete(lists, &library);
    // Wide enough for tab3 past the two fixed chips (the phone scrolls).
    UiHarness ui(QSize(720, 802));
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("PlaylistTabs"),
                    {{QStringLiteral("lists"), QVariant::fromValue(&lists)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("tab3")));
    ui.tap(ui.find(QStringLiteral("tab3")));
    QTRY_COMPARE(lists.shownTab(), QStringLiteral("1"));
    QCOMPARE(library.shownIndex(), 1);
    QCOMPARE(lists.shownList(), static_cast<MediaList*>(library.at(1)));
  }

  void theCrossClosesATab() {
    PlaylistLibrary library;
    library.create();
    MediaLists lists;
    complete(lists, &library);
    // Wide enough for tab3 past the two fixed chips (the phone scrolls).
    UiHarness ui(QSize(720, 802));
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("PlaylistTabs"),
                    {{QStringLiteral("lists"), QVariant::fromValue(&lists)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("tab3")));
    ui.tap(UiHarness::inside(ui.find(QStringLiteral("tab3")),
                             QStringLiteral("tabClose")));
    QTRY_COMPARE(library.count(), 1);
  }

  void plusCreatesAndShows() {
    PlaylistLibrary library;
    MediaLists lists;
    complete(lists, &library);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("PlaylistTabs"),
                    {{QStringLiteral("lists"), QVariant::fromValue(&lists)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("tabNew")));
    ui.tap(ui.find(QStringLiteral("tabNew")));
    QTRY_COMPARE(library.count(), 2);
    QCOMPARE(library.shownIndex(), 1);
    QCOMPARE(lists.shownTab(), QStringLiteral("1"));
  }
};

QTEST_MAIN(TestUiPlaylistTabs)
#include "tst_ui_playlisttabs.moc"
