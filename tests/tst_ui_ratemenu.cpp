// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QQuickItem>
#include <QRectF>
#include <QSettings>
#include <QSize>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <algorithm>

#include "drawwindows.h"
#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The bar and its menu, as PlayerControls lays them.
const QByteArray kScene =
    "import QtQuick\n"
    "import QtMultimedia\n"
    "import MediaControls\n"
    "import Ui\n"
    "Item {\n"
    "    id: scene\n"
    "    property alias compact: bar.compact\n"
    "    MediaPlayer { id: player }\n"
    "    PlaybackControl {\n"
    "        id: bar\n"
    "        objectName: \"bar\"\n"
    "        anchors.left: parent.left\n"
    "        anchors.right: parent.right\n"
    "        anchors.bottom: parent.bottom\n"
    "        mediaPlayer: player\n"
    "        popupOpen: menu.visible\n"
    "        onRateTapped: button => menu.openAt(button)\n"
    "    }\n"
    "    RateMenu { id: menu; bar: bar }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};  // The app's singleton.
  UiHarness ui;
  QQuickItem* root = nullptr;
  bool compact;

  explicit Scene(bool portrait)
      : ui(portrait ? QSize(360, 802) : QSize(802, 360)), compact(portrait) {}

  bool open() {
    root = ui.loadInline(kScene, {{QStringLiteral("compact"), compact}});
    return root != nullptr && QTest::qWaitForWindowExposed(&ui.view());
  }
  QQuickItem* bar() const { return ui.find(QStringLiteral("bar")); }
  QQuickItem* button() const {
    return ui.find(compact ? QStringLiteral("ratePortrait")
                           : QStringLiteral("rateLandscape"));
  }
  QQuickItem* option(int index) const {
    return ui.find(QStringLiteral("rate-%1").arg(index));
  }
  bool shown() const { return bar()->property("popupOpen").toBool(); }
  // Open and at rest: a tap while it comes in could miss its row.
  bool openMenu() {
    ui.tap(button());
    return QTest::qWaitFor([this] {
      const QObject* menu =
          root->findChild<QObject*>(QStringLiteral("rateMenu"));
      return menu != nullptr && menu->property("opened").toBool();
    });
  }
  static QRectF box(const QQuickItem* item) {
    return item->mapRectToScene(QRectF(QPointF(0, 0), item->size()));
  }
};

}  // namespace

// The playback bar's menu (the user, 2026-12-23: "Refaz o menu da barra
// seguindo a estética do app e configs"): the speeds in the app's glass, in
// the settings' radio rows.
class TestUiRateMenu : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  void aTapPicksASpeed_data() { orientations(); }
  void aTapPicksASpeed() {
    QFETCH(bool, portrait);
    Scene scene(portrait);
    QVERIFY(scene.open());
    QVERIFY(!scene.shown());
    QCOMPARE(scene.button()->property("text").toString(),
             QStringLiteral("1.0x"));
    QVERIFY(scene.openMenu());
    QVERIFY(scene.shown());  // The controls stay up meanwhile.
    QVERIFY(scene.option(2)->property("chosen").toBool());
    scene.ui.shot(portrait ? QStringLiteral("portrait")
                           : QStringLiteral("landscape"));
    scene.ui.tap(scene.option(3));
    QTRY_VERIFY(!scene.shown());
    QCOMPARE(scene.bar()->property("playbackRate").toDouble(), 1.25);
    QCOMPARE(scene.button()->property("text").toString(),
             QStringLiteral("1.25x"));
  }

  // Every speed on the window and above the button, in portrait and in
  // landscape's 360 dp of height, each row its own finger's place.
  void everySpeedIsInReach_data() { orientations(); }
  void everySpeedIsInReach() {
    QFETCH(bool, portrait);
    Scene scene(portrait);
    QVERIFY(scene.open());
    QVERIFY(scene.openMenu());
    const QRectF window(QPointF(0, 0), scene.ui.view().size());
    const QRectF button = Scene::box(scene.button());
    QQuickItem* glass = scene.ui.find(QStringLiteral("rateGlass"));
    QVERIFY(glass);
    QVERIFY(window.contains(Scene::box(glass)));
    QVERIFY(Scene::box(glass).bottom() <= button.top());
    for (int i = 0; i < 8; ++i) {
      QVERIFY(scene.option(i));
      QVERIFY(Scene::box(glass).contains(Scene::box(scene.option(i))));
      for (int j = 0; j < i; ++j)
        QVERIFY(!Scene::box(scene.option(i))
                     .intersects(Scene::box(scene.option(j))));
    }
  }

  // The floating panel in portrait is 40 dp narrower than the window, and
  // than five columns of 72: its buttons, lit ones too, stay on it.
  void theButtonsStayOnANarrowBar() {
    Scene scene(true);
    QVERIFY(scene.open());
    QQuickItem* bar = scene.bar();
    scene.root->setWidth(320);
    QTRY_COMPARE(bar->width(), 320.0);
    // The row lays its buttons out again with the next frame.
    int buttons = 0;
    const auto all_on = [&] {
      buttons = 0;
      const QRectF on = Scene::box(bar);
      const auto check = [&](auto&& self, QQuickItem* item) -> bool {
        if (!item->isVisible()) return true;
        if (item->property("iconSize").isValid()) {
          ++buttons;
          const QRectF box = Scene::box(item);
          if (box.left() < on.left() || box.right() > on.right()) return false;
        }
        return std::ranges::all_of(item->childItems(), [&](QQuickItem* child) {
          return self(self, child);
        });
      };
      return check(check, bar);
    };
    QTRY_VERIFY(all_on());
    QCOMPARE(buttons,
             8);  // The transport's five, files, full screen, playlist.
  }

  // The app's menu glass, and a tap outside only closes it.
  void itIsAMenuOfTheApp() {
    Scene scene(true);
    QVERIFY(scene.open());
    QVERIFY(scene.openMenu());
    QQuickItem* glass = scene.ui.find(QStringLiteral("rateGlass"));
    QVERIFY(glass);
    QVERIFY(
        glass->property("draw").value<owl::presentation::style::DrawMenu*>() !=
        nullptr);
    QTest::mouseClick(&scene.ui.view(), Qt::LeftButton, {}, QPoint(180, 60));
    QTRY_VERIFY(!scene.shown());
    QCOMPARE(scene.bar()->property("playbackRate").toDouble(), 1.0);
  }

 private:
  static void orientations() {
    QTest::addColumn<bool>("portrait");
    QTest::newRow("portrait") << true;
    QTest::newRow("landscape") << false;
  }
};

QTEST_MAIN(TestUiRateMenu)
#include "tst_ui_ratemenu.moc"
