// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QElapsedTimer>
#include <QImage>
#include <QPointF>
#include <QQuickItem>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>
#include <cstdlib>

#include "homefeed.h"
#include "preferences.h"
#include "render.h"
#include "staticvalues.h"
#include "tabs.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The home screen's parts as HomeScreen lays them out: the content beside
// the rail at its settled width, a sideways row (For you's) and a list
// that scrolls down, the rail's shade, the rail, and the swipe over all of
// them.
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    id: scene\n"
    "    required property HomeFeed feed\n"
    "    property bool blocked: false\n"
    "    width: 360\n"
    "    height: 802\n"
    "    Item {\n"
    "        id: content\n"
    "        objectName: \"content\"\n"
    "        x: rail.restWidth\n"
    "        width: scene.width - x\n"
    "        height: scene.height\n"
    "        ListView {\n"
    "            objectName: \"sidewaysRow\"\n"
    "            y: 100\n"
    "            width: parent.width\n"
    "            height: 120\n"
    "            orientation: ListView.Horizontal\n"
    "            model: 20\n"
    "            delegate: Rectangle { width: 100; height: 120; color: "
    "\"#333\" }\n"
    "        }\n"
    "        ListView {\n"
    "            objectName: \"grid\"\n"
    "            y: 260\n"
    "            width: parent.width\n"
    "            height: parent.height - y\n"
    "            model: 60\n"
    "            delegate: Rectangle { width: 200; height: 80; color: \"#444\" "
    "}\n"
    "        }\n"
    "    }\n"
    "    HomeTools {\n"
    "        id: tools\n"
    "        x: 200\n"
    "        y: 20\n"
    "        feed: scene.feed\n"
    "        listTools: true\n"
    "    }\n"
    "    RailShade {\n"
    "        anchors.fill: parent\n"
    "        rail: rail\n"
    "    }\n"
    "    HomeRail {\n"
    "        id: rail\n"
    "        objectName: \"rail\"\n"
    "        height: scene.height\n"
    "        tabs: HomeTabs {}\n"
    "        held: tools.menuOpen\n"
    "    }\n"
    "    RailSwipe {\n"
    "        anchors.fill: parent\n"
    "        rail: rail\n"
    "        content: content\n"
    "        blocked: scene.blocked\n"
    "    }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};  // The app's singleton.
  owl::library::home::HomeFeed feed;
  UiHarness ui;  // After the feed: its items go first.
  QQuickItem* root = nullptr;

  bool open() {
    root = ui.loadInline(
        kScene, {{QStringLiteral("feed"), QVariant::fromValue(&feed)}});
    return root != nullptr;
  }
  QQuickItem* rail() const { return ui.find(QStringLiteral("rail")); }
  QQuickItem* grid() const { return ui.find(QStringLiteral("grid")); }
  QQuickItem* row() const { return ui.find(QStringLiteral("sidewaysRow")); }
  QQuickItem* content() const { return ui.find(QStringLiteral("content")); }
  bool hidden() const { return rail()->property("hidden").toBool(); }
  bool expanded() const { return rail()->property("expanded").toBool(); }
  // The idle time out of the way, for the tests about the gestures.
  void slow() const { rail()->setProperty("hideAfter", 5000); }
};

// Left alone, the folded rail hides after foldedFor (5 s), then slides out:
// past QTRY_'s 5 s by a little (5200 ms on the cloud's runner).
constexpr int kIdleHidesMs = 8000;

}  // namespace

// The home rail hidden whole (the user's request, 2026-11-19): a second
// after the last touch, or swiped to the left anywhere on the home screen,
// and back with a swipe to the right; not over a sideways row nor a held
// thumbnail.
class TestUiHomeRail : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // Left alone it steps down (the user's choice, 2026-11-20; two seconds
  // open since 2026-11-22): open, two seconds fold it; folded, five more
  // hide it.
  void itStepsDownWhenIdle() {
    Scene scene;
    QVERIFY(scene.open());
    QCOMPARE(scene.rail()->property("hideAfter").toInt(), 2000);
    QCOMPARE(scene.rail()->property("foldedFor").toInt(), 5000);
    scene.rail()->setProperty("expanded", true);
    QTRY_VERIFY_WITH_TIMEOUT(!scene.expanded(), 3500);
    QVERIFY(!scene.hidden());
    QTRY_COMPARE(scene.rail()->width(), 36.0);
    QTRY_VERIFY_WITH_TIMEOUT(scene.hidden(), 7000);
    QTRY_COMPARE(scene.rail()->width(), 0.0);
    QCOMPARE(scene.content()->x(), 0.0);
  }

  void aHeldFingerKeepsIt() {
    Scene scene;
    QVERIFY(scene.open());
    scene.rail()->setProperty("foldedFor", 1000);
    scene.ui.press(scene.grid());
    // Past the folded rail's time (made a second here): only the finger
    // keeps it.
    scene.ui.keep(1500);
    QVERIFY(!scene.hidden());
    scene.ui.lift();
    QTRY_VERIFY_WITH_TIMEOUT(scene.hidden(), 2500);
  }

  void aSwipeRightBringsItBackThenOpensIt() {
    Scene scene;
    QVERIFY(scene.open());
    scene.slow();
    scene.rail()->setProperty("hidden", true);
    QTRY_COMPARE(scene.rail()->width(), 0.0);
    scene.ui.drag(scene.grid(), QPointF(60, 0));
    QTRY_VERIFY(!scene.hidden());
    QVERIFY(!scene.expanded());
    QTRY_COMPARE(scene.rail()->width(), 36.0);
    QCOMPARE(scene.content()->x(), 36.0);
    scene.ui.drag(scene.grid(), QPointF(120, 0));
    QTRY_VERIFY(scene.expanded());
    QTRY_COMPARE(scene.rail()->width(), 124.0);
  }

  void aSwipeLeftFoldsThenHides() {
    Scene scene;
    QVERIFY(scene.open());
    scene.slow();
    scene.rail()->setProperty("expanded", true);
    QTRY_COMPARE(scene.rail()->width(), 124.0);
    scene.ui.drag(scene.grid(), QPointF(-100, 0));
    QTRY_VERIFY(!scene.expanded());
    QVERIFY(!scene.hidden());
    QTRY_COMPARE(scene.rail()->width(), 36.0);
    scene.ui.drag(scene.grid(), QPointF(-60, 0));
    QTRY_VERIFY_WITH_TIMEOUT(scene.hidden(), kIdleHidesMs);
  }

  void aShortSwipeSnapsBack() {
    Scene scene;
    QVERIFY(scene.open());
    scene.slow();
    scene.ui.drag(scene.grid(), QPointF(-8, 0));
    // The snap's animation, had it moved (no fixed qWait: tests/CLAUDE.md).
    QElapsedTimer elapsed;
    elapsed.start();
    QTRY_VERIFY(elapsed.elapsed() > 300);
    QVERIFY(!scene.hidden());
    QTRY_COMPARE(scene.rail()->width(), 36.0);
  }

  void theSidewaysRowScrollsInstead() {
    Scene scene;
    QVERIFY(scene.open());
    scene.slow();
    scene.ui.drag(scene.row(), QPointF(-150, 0));
    QTRY_VERIFY(scene.row()->property("contentX").toReal() > 0);
    QVERIFY(!scene.hidden());
    QCOMPARE(scene.rail()->width(), 36.0);
  }

  void aVerticalScrollLeavesIt() {
    Scene scene;
    QVERIFY(scene.open());
    scene.slow();
    scene.ui.drag(scene.grid(), QPointF(0, -300));
    QTRY_VERIFY(scene.grid()->property("contentY").toReal() > 0);
    QVERIFY(!scene.hidden());
    QCOMPARE(scene.rail()->width(), 36.0);
  }

  void aHeldPreviewBlocksIt() {
    Scene scene;
    QVERIFY(scene.open());
    scene.slow();
    scene.root->setProperty("blocked", true);
    scene.ui.drag(scene.grid(), QPointF(-100, 0));
    QVERIFY(!scene.hidden());
    QCOMPARE(scene.rail()->width(), 36.0);
  }

  // A tab's icon goes to Home's tabs (For you, open, is reselected); an
  // action's still says chosen.
  void aTapOnAnIconStillChooses() {
    Scene scene;
    QVERIFY(scene.open());
    auto* tabs =
        scene.rail()->property("tabs").value<owl::presentation::ui::Tabs*>();
    QVERIFY(tabs);
    QSignalSpy reselected(tabs, &owl::presentation::ui::Tabs::reselected);
    QSignalSpy chosen(scene.rail(), SIGNAL(chosen(QString)));
    scene.ui.tap(scene.ui.find(QStringLiteral("rail_foryou")));
    QTRY_COMPARE(reselected.count(), 1);
    QCOMPARE(reselected.at(0).at(0).toString(), QStringLiteral("foryou"));
    scene.ui.tap(scene.ui.find(QStringLiteral("rail_folders")));
    QTRY_COMPARE(tabs->current(), QStringLiteral("folders"));
    QVERIFY(scene.ui.find(QStringLiteral("rail_folders"))
                ->property("selected")
                .toBool());
    QCOMPARE(chosen.count(), 0);
    scene.ui.tap(scene.ui.find(QStringLiteral("rail_settings")));
    QTRY_COMPARE(chosen.count(), 1);
    QCOMPARE(chosen.at(0).at(0).toString(), QStringLiteral("settings"));
    // The technical info and Quit (the user, 2026-12-23), under it.
    scene.ui.tap(scene.ui.find(QStringLiteral("rail_info")));
    QTRY_COMPARE(chosen.count(), 2);
    QCOMPARE(chosen.at(1).at(0).toString(), QStringLiteral("info"));
    scene.ui.tap(scene.ui.find(QStringLiteral("rail_quit")));
    QTRY_COMPARE(chosen.count(), 3);
    QCOMPARE(chosen.at(2).at(0).toString(), QStringLiteral("quit"));
    QTRY_VERIFY_WITH_TIMEOUT(scene.hidden(), kIdleHidesMs);
  }

  void anOpenMenuKeepsIt() {
    Scene scene;
    QVERIFY(scene.open());
    scene.ui.tap(scene.ui.find(QStringLiteral("sortButton")));
    QObject* menu = scene.root->findChild<QObject*>(QStringLiteral("sortMenu"));
    QVERIFY(menu);
    QTRY_VERIFY(menu->property("opened").toBool());
    QElapsedTimer elapsed;
    elapsed.start();
    QTRY_VERIFY(elapsed.elapsed() > 600);
    QVERIFY(!scene.hidden());
    QMetaObject::invokeMethod(menu, "close");
    QTRY_VERIFY_WITH_TIMEOUT(scene.hidden(), kIdleHidesMs);
  }

  // The open rail has no veil (the user, 2026-11-20: "tira o véu do trilho
  // e use sombra"): the content keeps its color; its shadow, deeper open
  // than folded, falls away from the lamp; a tap on the content folds it.
  void theOpenRailCastsAShadowNotAVeil() {
    Scene scene;
    QVERIFY(scene.open());
    scene.slow();
    QQuickItem* shadow = scene.ui.find(QStringLiteral("railShadow"));
    QVERIFY(shadow);
    // How high the rail stands, and so its shadow, is C++'s (ShadowRail,
    // Render): folded at its own height, higher and softer open.
    const QObject* cast = shadow->property("draw").value<QObject*>();
    QVERIFY(cast);
    QCOMPARE(cast->property("shadowBlur").toReal(),
             owl::presentation::style::Render::cast(
                 owl::presentation::style::StaticValues::kRailDepth)
                 .blur);
    if (!scene.ui.drawsShaders()) {
      QSKIP("No shaders offscreen (software scene graph): QT_QPA_PLATFORM=xcb");
    }
    const QImage folded = scene.ui.view().grabWindow();
    scene.rail()->setProperty("expanded", true);
    QTRY_COMPARE(scene.rail()->width(), 124.0);
    QTRY_COMPARE(cast->property("shadowBlur").toReal(),
                 owl::presentation::style::Render::cast(
                     owl::presentation::style::StaticValues::kRailDepth +
                     owl::presentation::style::StaticValues::kRailOpenDepth)
                     .blur);
    const QImage open = scene.ui.view().grabWindow();
    QVERIFY(!folded.isNull() && !open.isNull());
    const qreal ratio = open.devicePixelRatio();
    const auto at = [ratio](const QImage& image, int x, int y) {
      return QColor(image.pixel(static_cast<int>(x * ratio),
                                static_cast<int>(y * ratio)))
          .lightness();
    };
    // A grid row (#444) away from the rail: as it was folded, no veil.
    QCOMPARE(at(open, 220, 400), at(folded, 220, 400));
    // Its shadow falls away from the lamp (Lamp, 2026-11-28: down and to
    // the left, under the rail and off the screen), not beside it over the
    // content: right beside the open rail, as away from it.
    QVERIFY2(std::abs(at(open, 130, 400) - at(open, 220, 400)) <= 5,
             qPrintable(QStringLiteral("%1 %2")
                            .arg(at(open, 130, 400))
                            .arg(at(open, 220, 400))));
    scene.ui.tap(scene.grid());
    QTRY_VERIFY(!scene.expanded());
  }

  // The home screen's top line goes and comes back with the rail
  // (barsShown: HomeScreen's height for it).
  void theTopBarFollowsTheRail() {
    Scene scene;
    QVERIFY(scene.open());
    QCOMPARE(scene.rail()->property("barsShown").toReal(), 1.0);
    QTRY_VERIFY_WITH_TIMEOUT(scene.hidden(), kIdleHidesMs);
    QTRY_COMPARE(scene.rail()->property("barsShown").toReal(), 0.0);
    scene.slow();
    scene.ui.drag(scene.grid(), QPointF(60, 0));
    QTRY_COMPARE(scene.rail()->property("barsShown").toReal(), 1.0);
  }

  void comingBackShowsItFolded() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY_WITH_TIMEOUT(scene.hidden(), kIdleHidesMs);
    scene.rail()->setVisible(false);
    scene.rail()->setVisible(true);
    QVERIFY(!scene.hidden());
    QTRY_VERIFY_WITH_TIMEOUT(scene.hidden(), kIdleHidesMs);
  }
};

QTEST_MAIN(TestUiHomeRail)
#include "tst_ui_homerail.moc"
