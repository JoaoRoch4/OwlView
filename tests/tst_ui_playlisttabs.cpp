// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QStandardPaths>
#include <QTest>
#include <QVariant>

#include "playlistlibrary.h"
#include "uiharness.h"

// The playlist drawer's tabs (PlaylistTabs.qml) as the finger uses them: the
// first screen test, which also proves the harness.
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

  void tappingAChipShowsIt() {
    PlaylistLibrary library;
    library.create();
    UiHarness ui;
    QVERIFY(
        ui.load(QStringLiteral("MediaPlayer"), QStringLiteral("PlaylistTabs"),
                {{QStringLiteral("library"), QVariant::fromValue(&library)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("tab1")));
    ui.tap(ui.find(QStringLiteral("tab1")));
    QTRY_COMPARE(library.shownIndex(), 1);
  }

  void theCrossClosesATab() {
    PlaylistLibrary library;
    library.create();
    UiHarness ui;
    QVERIFY(
        ui.load(QStringLiteral("MediaPlayer"), QStringLiteral("PlaylistTabs"),
                {{QStringLiteral("library"), QVariant::fromValue(&library)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("tab1")));
    ui.tap(UiHarness::inside(ui.find(QStringLiteral("tab1")),
                             QStringLiteral("tabClose")));
    QTRY_COMPARE(library.count(), 1);
  }

  void plusCreatesAndShows() {
    PlaylistLibrary library;
    UiHarness ui;
    QVERIFY(
        ui.load(QStringLiteral("MediaPlayer"), QStringLiteral("PlaylistTabs"),
                {{QStringLiteral("library"), QVariant::fromValue(&library)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("tabNew")));
    ui.tap(ui.find(QStringLiteral("tabNew")));
    QTRY_COMPARE(library.count(), 2);
    QCOMPARE(library.shownIndex(), 1);
  }
};

QTEST_MAIN(TestUiPlaylistTabs)
#include "tst_ui_playlisttabs.moc"
