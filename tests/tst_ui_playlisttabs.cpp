// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QQuickItem>
#include <QSignalSpy>
#include <QSize>
#include <QStandardPaths>
#include <QTest>
#include <QVariant>

#include "medialists.h"
#include "playlistlibrary.h"
#include "playlistmodel.h"
#include "preferences.h"
#include "uiharness.h"

namespace {

// MediaLists as Main.qml makes it: its library set, then completed.
void complete(owl::library::MediaLists& lists,
              owl::library::playlist::PlaylistLibrary* library) {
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

  // The app's singleton (main()'s in the app): the dialogs' glass reads it
  // (GlassSurface, 2026-11-20).
  owl::core::Preferences prefs_{nullptr};

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Every test starts with no saved state.
  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  }

  void historyOnlineAndDeviceComeFirst() {
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("PlaylistTabs"),
                    {{QStringLiteral("lists"), QVariant::fromValue(&lists)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("tab2")));
    // Each with an SVG before its title, no emoji (2026-11-24).
    QCOMPARE(ui.find(QStringLiteral("tab0"))->property("label").toString(),
             QStringLiteral("History"));
    QCOMPARE(ui.find(QStringLiteral("tab1"))->property("label").toString(),
             QStringLiteral("Online"));
    QCOMPARE(ui.find(QStringLiteral("tab2"))->property("label").toString(),
             QStringLiteral("Device"));
    QCOMPARE(ui.find(QStringLiteral("tab2"))->property("iconName").toString(),
             QStringLiteral("smartphone"));
    ui.tap(ui.find(QStringLiteral("tab2")));
    QTRY_COMPARE(lists.shownTab(), QStringLiteral("device"));
    ui.tap(ui.find(QStringLiteral("tab1")));
    QTRY_COMPARE(lists.shownTab(), QStringLiteral("online"));
    ui.tap(ui.find(QStringLiteral("tab0")));
    QTRY_COMPARE(lists.shownTab(), QStringLiteral("history"));
    // None closes.
    for (const char* fixed : {"tab0", "tab1", "tab2"}) {
      QVERIFY(!UiHarness::inside(ui.find(QLatin1String(fixed)),
                                 QStringLiteral("tabClose")));
    }
  }

  void tappingAChipShowsIt() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    owl::library::MediaLists lists;
    complete(lists, &library);
    // Wide enough for tab4 past the three fixed chips (the phone scrolls).
    UiHarness ui(QSize(720, 802));
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("PlaylistTabs"),
                    {{QStringLiteral("lists"), QVariant::fromValue(&lists)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("tab4")));
    ui.tap(ui.find(QStringLiteral("tab4")));
    QTRY_COMPARE(lists.shownTab(), QStringLiteral("1"));
    QCOMPARE(library.shownIndex(), 1);
    QCOMPARE(lists.shownList(),
             static_cast<owl::library::MediaList*>(library.at(1)));
  }

  // The chip already on show, tapped again: the list goes back to its top
  // (reselected, the user's request of 2026-11-20); the list stays.
  void tappingTheShownChipAsksForTheTop() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    owl::library::MediaLists lists;
    complete(lists, &library);
    UiHarness ui(QSize(720, 802));
    QQuickItem* tabs =
        ui.load(QStringLiteral("MediaPlayer"), QStringLiteral("PlaylistTabs"),
                {{QStringLiteral("lists"), QVariant::fromValue(&lists)}});
    QVERIFY(tabs);
    QSignalSpy reselected(tabs, SIGNAL(reselected()));
    lists.showTab(QStringLiteral("history"));
    QTRY_VERIFY(ui.find(QStringLiteral("tab0")));
    ui.tap(ui.find(QStringLiteral("tab0")));
    QTRY_COMPARE(reselected.count(), 1);
    QCOMPARE(lists.shownTab(), QStringLiteral("history"));
    ui.tap(ui.find(QStringLiteral("tab1")));
    QTRY_COMPARE(lists.shownTab(), QStringLiteral("online"));
    QCOMPARE(reselected.count(), 1);
    QTRY_VERIFY(ui.find(QStringLiteral("tab4")));
    ui.tap(ui.find(QStringLiteral("tab4")));
    QTRY_COMPARE(lists.shownTab(), QStringLiteral("1"));
    ui.tap(ui.find(QStringLiteral("tab4")));
    QTRY_COMPARE(reselected.count(), 2);
  }

  void theCrossClosesATab() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    owl::library::MediaLists lists;
    complete(lists, &library);
    // Wide enough for tab4 past the three fixed chips (the phone scrolls).
    UiHarness ui(QSize(720, 802));
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("PlaylistTabs"),
                    {{QStringLiteral("lists"), QVariant::fromValue(&lists)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("tab4")));
    ui.tap(UiHarness::inside(ui.find(QStringLiteral("tab4")),
                             QStringLiteral("tabClose")));
    QTRY_COMPARE(library.count(), 1);
  }

  // A playlist's chip held: Rename, the new name typed and confirmed.
  void holdingAChipRenamesIt() {
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    UiHarness ui(QSize(720, 802));
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("PlaylistTabs"),
                    {{QStringLiteral("lists"), QVariant::fromValue(&lists)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("tab3")));
    ui.hold(ui.find(QStringLiteral("tab3")));
    QTRY_VERIFY(ui.find(QStringLiteral("tabRename")) &&
                ui.find(QStringLiteral("tabRename"))->isVisible());
    ui.tap(ui.find(QStringLiteral("tabRename")));
    QTRY_VERIFY(ui.find(QStringLiteral("renameField")) &&
                ui.find(QStringLiteral("renameField"))->hasActiveFocus());
    ui.type(QStringLiteral("Filmes"));  // Over the old name, all selected.
    ui.tap(ui.find(QStringLiteral("renameConfirm")));
    QTRY_COMPARE(library.at(0)->title(), QStringLiteral("Filmes"));
  }

  // A playlist's chip held: Delete, as its ✕.
  void holdingAChipDeletesIt() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    owl::library::MediaLists lists;
    complete(lists, &library);
    UiHarness ui(QSize(720, 802));
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("PlaylistTabs"),
                    {{QStringLiteral("lists"), QVariant::fromValue(&lists)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("tab4")));
    ui.hold(ui.find(QStringLiteral("tab4")));
    QTRY_VERIFY(ui.find(QStringLiteral("tabDelete")) &&
                ui.find(QStringLiteral("tabDelete"))->isVisible());
    ui.tap(ui.find(QStringLiteral("tabDelete")));
    QTRY_COMPARE(library.count(), 1);
  }

  void plusCreatesAndShows() {
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    complete(lists, &library);
    // Wide enough for + past the three fixed chips (the phone scrolls).
    UiHarness ui(QSize(720, 802));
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
