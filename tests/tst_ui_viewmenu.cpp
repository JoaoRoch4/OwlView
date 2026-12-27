// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QTest>
#include <QVariant>

#include "preferences.h"
#include "tilelayout.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// A drawer's view button over its layout (PlaylistInfo, FileBrowserPanel).
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    width: 360\n"
    "    height: 640\n"
    "    property TileLayout layout: TileLayout {}\n"
    "    ViewButton {\n"
    "        objectName: \"viewButton\"\n"
    "        x: 280\n"
    "        y: 8\n"
    "        layout: parent.layout\n"
    "    }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};  // The hold time.
  UiHarness ui;
  QQuickItem* root = nullptr;

  bool open() {
    root = ui.loadInline(kScene, {});
    return root != nullptr;
  }
  owl::presentation::ui::TileLayout* layout() const {
    return root->property("layout").value<owl::presentation::ui::TileLayout*>();
  }
};

}  // namespace

// The one view menu (ViewMenu, 2026-12-15) on a drawer: its four views, no
// column count.
class TestUiViewMenu : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // A hold offers the four; a tap on Square shows the squares.
  void holdPicksSquare() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.layout());
    QQuickItem* button = scene.ui.find(QStringLiteral("viewButton"));
    QVERIFY(button);
    scene.ui.hold(button);
    QObject* menu = scene.root->findChild<QObject*>(QStringLiteral("viewMenu"));
    QVERIFY(menu);
    QTRY_VERIFY(menu->property("opened").toBool());
    for (const int mode : {0, 6, 1, 3}) {
      QQuickItem* entry = scene.ui.find(QStringLiteral("view_%1").arg(mode));
      QVERIFY2(entry, qPrintable(QString::number(mode)));
      QVERIFY(entry->isVisible());
    }
    QQuickItem* masonry = scene.ui.find(QStringLiteral("view_0"));
    QVERIFY(masonry->property("checked").toBool());
    scene.ui.shot(QStringLiteral("drawer-view-menu"));
    scene.ui.tap(scene.ui.find(QStringLiteral("view_6")));
    QTRY_COMPARE(scene.layout()->mode(),
                 owl::presentation::ui::TileLayout::Square);
    QTRY_VERIFY(!menu->property("opened").toBool());
  }

  // The blur's switch, under the views (the user, 2026-12-26: "Faz um togle
  // logo no menu"): checked while on, whoever switched it.
  void theBlurIsInTheMenu() {
    Scene scene;
    scene.prefs.setBlurThumbs(false);
    QVERIFY(scene.open());
    QQuickItem* button = scene.ui.find(QStringLiteral("viewButton"));
    QObject* menu = scene.root->findChild<QObject*>(QStringLiteral("viewMenu"));
    QVERIFY(menu);
    for (const bool on : {true, false}) {
      scene.ui.hold(button);
      QTRY_VERIFY(menu->property("opened").toBool());
      QQuickItem* blur = scene.ui.find(QStringLiteral("view_blur"));
      QVERIFY(blur);
      QVERIFY(blur->isVisible());
      // The user, 2026-12-27: "Privacidade".
      QCOMPARE(blur->property("text").toString(), QStringLiteral("Privacy"));
      QCOMPARE(blur->property("checked").toBool(), !on);
      scene.ui.shot(QStringLiteral("view-menu-blur"));
      scene.ui.tap(blur);
      QTRY_COMPARE(scene.prefs.blurThumbs(), on);
      QTRY_VERIFY(!menu->property("visible").toBool());
    }
    // From the command: the menu follows.
    scene.prefs.setBlurThumbs(true);
    scene.ui.hold(button);
    QTRY_VERIFY(menu->property("opened").toBool());
    QVERIFY(scene.ui.find(QStringLiteral("view_blur"))
                ->property("checked")
                .toBool());
    scene.prefs.setBlurThumbs(false);
  }

  // The phone's lock left shut: the menu's mark is there again the next time.
  void theBlurStaysWhileTheLockIsShut() {
    owl::core::Preferences prefs(
        nullptr, [] { owl::android::app::ScreenLock::answer(false); });
    prefs.setBlurThumbs(true);
    UiHarness ui;
    QQuickItem* root = ui.loadInline(kScene, {});
    QVERIFY(root);
    QQuickItem* button = ui.find(QStringLiteral("viewButton"));
    QObject* menu = root->findChild<QObject*>(QStringLiteral("viewMenu"));
    QVERIFY(menu);
    ui.hold(button);
    QTRY_VERIFY(menu->property("opened").toBool());
    ui.tap(ui.find(QStringLiteral("view_blur")));
    QTRY_VERIFY(!menu->property("visible").toBool());
    QVERIFY(prefs.blurThumbs());
    // Its items are only in the window while it is open.
    ui.hold(button);
    QTRY_VERIFY(menu->property("opened").toBool());
    QQuickItem* blur = ui.find(QStringLiteral("view_blur"));
    QVERIFY(blur);
    QVERIFY(blur->property("checked").toBool());
  }

  // A drawer's masonry has its column count too (the universal masonry,
  // 2026-12-16): the combo shows on a drawer as on the Home.
  void columnsOnADrawer() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* button = scene.ui.find(QStringLiteral("viewButton"));
    scene.ui.hold(button);
    QObject* menu = scene.root->findChild<QObject*>(QStringLiteral("viewMenu"));
    QTRY_VERIFY(menu->property("opened").toBool());
    QQuickItem* row = scene.ui.find(QStringLiteral("columnsRow"));
    QVERIFY(row);
    QVERIFY(row->isVisible());
  }

  // A tap: the next view, Masonry, Square, Double row, List.
  void tapCycles() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* button = scene.ui.find(QStringLiteral("viewButton"));
    for (const auto mode : {owl::presentation::ui::TileLayout::Square,
                            owl::presentation::ui::TileLayout::Double,
                            owl::presentation::ui::TileLayout::List,
                            owl::presentation::ui::TileLayout::Masonry}) {
      scene.ui.tap(button);
      QTRY_COMPARE(scene.layout()->mode(), mode);
    }
  }
};

QTEST_MAIN(TestUiViewMenu)
#include "tst_ui_viewmenu.moc"
