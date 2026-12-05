// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QQuickItem>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "playlistlibrary.h"
#include "playlistmodel.h"
#include "preferences.h"
#include "uiharness.h"

namespace {

QUrl file(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral("/m/") + QLatin1String(name));
}

}  // namespace

// The playlists' window (PlaylistsDialog, the user's requests of
// 2026-11-16) as the finger uses it: every playlist to pick, one to make,
// and where an entry goes with the playlists holding it already marked.
class TestUiPlaylistsDialog : public QObject {
  Q_OBJECT

  // The app's singleton (main()'s in the app): the dialogs' glass reads it
  // (GlassSurface, 2026-11-20).
  owl::core::Preferences prefs_{nullptr};

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  }

  // The drawer's 🗄: every playlist; a tap picks one and closes.
  void aTapPicksAPlaylist() {
    owl::library::playlist::PlaylistLibrary library;
    library.create();
    UiHarness ui;
    QObject* dialog = ui.loadPopup(
        QStringLiteral("MediaPlayer"), QStringLiteral("PlaylistsDialog"),
        {{QStringLiteral("library"), QVariant::fromValue(&library)}});
    QVERIFY(dialog);
    QVERIFY(QMetaObject::invokeMethod(dialog, "showPlaylists"));
    QTRY_VERIFY(ui.find(QStringLiteral("playlist1")) &&
                ui.find(QStringLiteral("playlist1"))->isVisible());
    ui.shot(QStringLiteral("playlists"));
    QSignalSpy picked(dialog, SIGNAL(picked(int)));
    ui.tap(ui.find(QStringLiteral("playlist1")));
    QTRY_COMPARE(picked.count(), 1);
    QCOMPARE(picked.at(0).at(0).toInt(), 1);
    QTRY_VERIFY(!dialog->property("opened").toBool());
  }

  // "New playlist" makes one and picks it.
  void newPlaylistMakesAndPicksIt() {
    owl::library::playlist::PlaylistLibrary library;
    UiHarness ui;
    QObject* dialog = ui.loadPopup(
        QStringLiteral("MediaPlayer"), QStringLiteral("PlaylistsDialog"),
        {{QStringLiteral("library"), QVariant::fromValue(&library)}});
    QVERIFY(dialog);
    QVERIFY(QMetaObject::invokeMethod(dialog, "showPlaylists"));
    QTRY_VERIFY(ui.find(QStringLiteral("newPlaylist")) &&
                ui.find(QStringLiteral("newPlaylist"))->isVisible());
    QSignalSpy picked(dialog, SIGNAL(picked(int)));
    ui.tap(ui.find(QStringLiteral("newPlaylist")));
    QTRY_COMPARE(library.count(), 2);
    QTRY_COMPARE(picked.count(), 1);
    QCOMPARE(picked.at(0).at(0).toInt(), 1);
  }

  // Adding: the playlist that holds the entry already wears ✓, the other
  // doesn't (each its own, the user's report of 2026-11-16).
  void addingMarksOnlyWhereItIs() {
    owl::library::playlist::PlaylistLibrary library;
    library.at(0)->append({file("a.mp4")});
    library.create();
    UiHarness ui;
    QObject* dialog = ui.loadPopup(
        QStringLiteral("MediaPlayer"), QStringLiteral("PlaylistsDialog"),
        {{QStringLiteral("library"), QVariant::fromValue(&library)}});
    QVERIFY(dialog);
    QVERIFY(
        QMetaObject::invokeMethod(dialog, "addTo", Q_ARG(QUrl, file("a.mp4"))));
    QTRY_VERIFY(ui.find(QStringLiteral("playlist1")) &&
                ui.find(QStringLiteral("playlist1"))->isVisible());
    ui.shot(QStringLiteral("adding"));
    QVERIFY(UiHarness::inside(ui.find(QStringLiteral("playlist0")),
                              QStringLiteral("holding"))
                ->isVisible());
    QVERIFY(!UiHarness::inside(ui.find(QStringLiteral("playlist1")),
                               QStringLiteral("holding"))
                 ->isVisible());
  }
};

QTEST_MAIN(TestUiPlaylistsDialog)
#include "tst_ui_playlistsdialog.moc"
