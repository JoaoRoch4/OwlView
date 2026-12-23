// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>

#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// A light video under the controls' surface, as Main.qml lays it: the bar
// across the bottom, or the floating panel off the edges (20 dp, as in
// portrait) and lifted.
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "Item {\n"
    "    id: scene\n"
    "    width: 360\n"
    "    height: 802\n"
    "    property bool floating: false\n"
    "    Rectangle {\n"
    "        anchors.fill: parent\n"
    "        color: \"#d0d0d0\"\n"
    "    }\n"
    "    ControlsSurface {\n"
    "        objectName: \"surface\"\n"
    "        x: scene.floating ? 20 : 0\n"
    "        y: scene.floating ? 600 : 624\n"
    "        width: scene.width - 2 * x\n"
    "        height: 150\n"
    "        floating: scene.floating\n"
    "    }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};
  UiHarness ui;
  QQuickItem* root = nullptr;

  bool open(bool floating) {
    root = ui.loadInline(kScene, {{QStringLiteral("floating"), floating}});
    return root != nullptr;
  }
  QQuickItem* surface() const { return ui.find(QStringLiteral("surface")); }
  QQuickItem* shadow() const {
    return ui.find(QStringLiteral("controlsShadow"));
  }
  // Not const: QQuickWindow::grabWindow() isn't.
  int lightness(int x, int y) {
    const QImage image = ui.view().grabWindow();
    const qreal ratio = image.devicePixelRatio();
    return QColor(image.pixel(static_cast<int>(x * ratio),
                              static_cast<int>(y * ratio)))
        .lightness();
  }
};

}  // namespace

// The controls' surface over the video (the user, 2026-11-20): the bar,
// square and without a shadow (its veil is Main.qml's), and the floating
// panel, rounded, casting a shadow on the video.
class TestUiControlsSurface : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theBarIsSquareWithoutAShadow() {
    Scene scene;
    QVERIFY(scene.open(false));
    QVERIFY(scene.shadow());
    QVERIFY(!scene.shadow()->isVisible());
    QCOMPARE(scene.surface()->property("radius").toReal(), 0.0);
    // The app's glass, its glow along the top, and never a blur: the video
    // under it moves.
    QVERIFY(scene.ui.find(QStringLiteral("controlsGlow"))->isVisible());
    QCOMPARE(scene.ui.find(QStringLiteral("controlsGlass"))
                 ->property("blurred")
                 .toBool(),
             false);
    // Right above the bar, the video as it is.
    QCOMPARE(scene.lightness(180, 620), scene.lightness(180, 300));
  }

  void theFloatingPanelIsRoundedAndCastsAShadow() {
    Scene scene;
    QVERIFY(scene.open(true));
    if (!scene.ui.drawsShaders()) {
      QSKIP("No shaders offscreen (software scene graph): QT_QPA_PLATFORM=xcb");
    }
    QVERIFY(scene.shadow()->isVisible());
    QCOMPARE(scene.surface()->property("radius").toReal(), 22.0);
    const int video = scene.lightness(180, 300);
    // Below the panel and beside it, its shadow on the video.
    const int below = scene.lightness(180, 756);
    const int beside = scene.lightness(12, 680);
    QVERIFY2(below < video - 10 && beside < video - 5,
             qPrintable(
                 QStringLiteral("%1 %2 %3").arg(below).arg(beside).arg(video)));
  }
};

QTEST_MAIN(TestUiControlsSurface)
#include "tst_ui_controlssurface.moc"
