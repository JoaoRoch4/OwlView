// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QQuickItem>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>

#include "homefeed.h"
#include "preferences.h"
#include "tilelayout.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The home screen's top line options (HomeTools) over a masonry tile: the
// tile names itself while the feed says so.
const QByteArray kScene =
    "import QtQuick\n"
    "import MediaPlayer\n"
    "import io.qt.filenameprovider\n"
    "Column {\n"
    "    id: column\n"
    "    required property HomeFeed feed\n"
    "    property bool inFolder: false\n"
    "    HomeTools {\n"
    "        objectName: \"homeTools\"\n"
    "        feed: column.feed\n"
    "        listTools: true\n"
    "        inFolder: column.inFolder\n"
    "    }\n"
    "    HomeMasonryTile {\n"
    "        width: 170\n"
    "        height: 240\n"
    "        showName: column.feed.names\n"
    "        item: ({ name: \"clip.mp4\", chip: \"01:12\",\n"
    "                 source: \"file:///m/clip.mp4\" })\n"
    "    }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{
      nullptr};  // The app's singleton (the tiles' hold time).
  owl::library::home::HomeFeed feed;
  UiHarness ui;  // After the feed: its items go first.
  QQuickItem* root = nullptr;

  bool open() {
    root = ui.loadInline(
        kScene, {{QStringLiteral("feed"), QVariant::fromValue(&feed)}});
    return root != nullptr;
  }
  QQuickItem* tools() const { return ui.find(QStringLiteral("homeTools")); }
  QQuickItem* button() const { return ui.find(QStringLiteral("namesButton")); }
  QQuickItem* name() const { return ui.find(QStringLiteral("tileName")); }
};

}  // namespace

// The masonry's titles under an "i" (the user's request, 2026-11-18: For
// you's Recommended showed only the picture and its length).
class TestUiHomeTitles : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // Off at first; a tap on the "i" names the tile, another hides it again.
  void theButtonShowsAndHidesTheTitles() {
    Scene scene;
    scene.feed.setView(owl::presentation::ui::TileLayout::Masonry);
    QVERIFY(scene.open());
    QQuickItem* button = scene.button();
    QQuickItem* name = scene.name();
    QVERIFY(button);
    QVERIFY(name);
    QVERIFY(button->isVisible());
    QVERIFY(!name->isVisible());
    scene.ui.tap(button);
    QTRY_VERIFY(scene.feed.names());
    QTRY_VERIFY(name->isVisible());
    QCOMPARE(name->property("text").toString(), QStringLiteral("clip.mp4"));
    QVERIFY(button->property("active").toBool());
    scene.ui.shot(QStringLiteral("titles"));
    scene.ui.tap(button);
    QTRY_VERIFY(!scene.feed.names());
    QTRY_VERIFY(!name->isVisible());
  }

  // In One column too; Double row and List name their tiles anyway, so
  // there the "i" goes.
  void onlyWhereTheTilesHaveNoName() {
    Scene scene;
    scene.feed.setView(owl::presentation::ui::TileLayout::Single);
    QVERIFY(scene.open());
    QQuickItem* button = scene.button();
    QVERIFY(button);
    QVERIFY(button->isVisible());
    scene.feed.setView(owl::presentation::ui::TileLayout::Double);
    QTRY_VERIFY(!button->isVisible());
    scene.feed.setView(owl::presentation::ui::TileLayout::List);
    QTRY_VERIFY(!button->isVisible());
  }

  // In the top line since design B (2026-11-19): a tap the next view, a
  // hold the four in a menu.
  void theViewButtonCyclesAndHoldPicks() {
    Scene scene;
    scene.feed.setView(owl::presentation::ui::TileLayout::Masonry);
    QVERIFY(scene.open());
    QQuickItem* view = scene.ui.find(QStringLiteral("viewButton"));
    QVERIFY(view);
    const owl::presentation::ui::TileLayout::ViewMode before =
        scene.feed.view();
    scene.ui.tap(view);
    QTRY_VERIFY(scene.feed.view() != before);
    QObject* menu = scene.root->findChild<QObject*>(QStringLiteral("viewMenu"));
    QVERIFY(menu);
    scene.ui.hold(view);
    QTRY_VERIFY(menu->property("opened").toBool());
    QVERIFY(scene.tools()->property("menuOpen").toBool());
  }

  // "Add this folder" only in an open folder, where a tap asks for it.
  void addFolderOnlyInAFolder() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* add = scene.ui.find(QStringLiteral("addFolderButton"));
    QVERIFY(add);
    QVERIFY(!add->isVisible());
    scene.root->setProperty("inFolder", true);
    QTRY_VERIFY(add->isVisible());
    QSignalSpy asked(scene.tools(), SIGNAL(addFolder()));
    scene.ui.tap(add);
    QTRY_COMPARE(asked.count(), 1);
  }
};

QTEST_MAIN(TestUiHomeTitles)
#include "tst_ui_hometitles.moc"
