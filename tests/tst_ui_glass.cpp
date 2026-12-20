// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QPointF>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>
#include <cstdlib>

#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// A striped backdrop with a glass panel over its right half, a bar's
// shadow, and a shade over a white strip (the Vulkanic Ashes' depth).
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    id: scene\n"
    "    width: 360\n"
    "    height: 802\n"
    "    property real panelShown: 1\n"
    "    property real barShown: 1\n"
    "    Item {\n"
    "        id: back\n"
    "        anchors.fill: parent\n"
    "        Repeater {\n"
    "            model: 20\n"
    "            delegate: Rectangle {\n"
    "                required property int index\n"
    "                y: index * 40\n"
    "                width: 360\n"
    "                height: 20\n"
    "                color: \"#c04040\"\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "    GlassSurface {\n"
    "        objectName: \"glass\"\n"
    "        x: 180\n"
    "        width: 180\n"
    "        height: 400\n"
    "        draw: DrawBar {}\n"
    "        backdrop: back\n"
    "        shown: scene.panelShown\n"
    "    }\n"
    "    BarShadow {\n"
    "        objectName: \"barShadow\"\n"
    "        y: 400\n"
    "        width: 360\n"
    "        shown: scene.barShown\n"
    "    }\n"
    "    Rectangle {\n"
    "        y: 600\n"
    "        width: 360\n"
    "        height: 100\n"
    "        color: \"white\"\n"
    "        EasedShade {\n"
    "            anchors.fill: parent\n"
    "            from: 0\n"
    "            to: 0.45\n"
    "        }\n"
    "    }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};
  UiHarness ui;
  QQuickItem* root = nullptr;

  bool open() {
    root = ui.loadInline(kScene, {});
    return root != nullptr;
  }
  QQuickItem* blur() const { return ui.find(QStringLiteral("glassBlur")); }
  QQuickItem* sheen() const { return ui.find(QStringLiteral("glassSheen")); }
  QQuickItem* corner() const { return ui.find(QStringLiteral("glassLight")); }
  QQuickItem* topEdge() const {
    return ui.find(QStringLiteral("glassTopEdge"));
  }
  QQuickItem* sideEdge() const {
    return ui.find(QStringLiteral("glassSideEdge"));
  }
  QQuickItem* grain() const { return ui.find(QStringLiteral("glassGrain")); }
};

int lightness(const QImage& image, int x, int y) {
  return QColor(image.pixel(x, y)).lightness();
}

// How far a red stripe of the backdrop stands out from the white gap under
// it, seen at x (in dp): the mean lightness of the stripe's middle row
// (y 210) against the gap's (y 230), over 40 dp, past the frosting's 4 px
// grain.
int stripeContrast(const QImage& image, int x) {
  const qreal ratio = image.devicePixelRatio();
  const auto row = [&image, ratio, x](int y) {
    int sum = 0;
    for (int dx = 0; dx < 40; ++dx) {
      sum += QColor(image.pixel(static_cast<int>((x + dx) * ratio),
                                static_cast<int>(y * ratio)))
                 .lightness();
    }
    return sum / 40;
  };
  return std::abs(row(210) - row(230));
}

// How much of the backdrop's red shows through the panel: the mean of red
// less green over most of it (x 200 to 340, y 20 to 380, in dp), 0 when the
// panel shows only its own grey.
int redness(const QImage& image) {
  const qreal ratio = image.devicePixelRatio();
  int sum = 0;
  int count = 0;
  for (int y = 20; y < 380; y += 5) {
    for (int x = 200; x < 340; x += 5) {
      const QColor color(image.pixel(static_cast<int>(x * ratio),
                                     static_cast<int>(y * ratio)));
      sum += color.red() - color.green();
      ++count;
    }
  }
  return sum / count;
}

}  // namespace

// The Vulkanic Ashes glass, depth and light in the app (the user's request,
// 2026-11-20), and its two switches in Settings → Appearance.
class TestUiGlass : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // Both switches on (the defaults): the blur of what is behind, the sheen.
  void glassBlursWhatIsBehind() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.blur());
    QVERIFY(scene.sheen());
    QTRY_VERIFY(scene.blur()->isVisible());
    QVERIFY(scene.sheen()->isVisible());
    scene.ui.shot(QStringLiteral("glass"));
  }

  // The blur draws (glass-blur): under the panel the backdrop's stripes run
  // into each other, where with the blur off they show sharp through the
  // tint.
  void theBlurSoftensWhatIsBehind() {
    Scene scene;
    QVERIFY(scene.open());
    if (!scene.ui.drawsShaders()) {
      QSKIP("No shaders offscreen (software scene graph): QT_QPA_PLATFORM=xcb");
    }
    scene.prefs.setGlassBlur(false);
    QTRY_VERIFY(!scene.blur()->isVisible());
    const int sharp = stripeContrast(scene.ui.view().grabWindow(), 250);
    QVERIFY2(sharp > 20, qPrintable(QString::number(sharp)));
    scene.prefs.setGlassBlur(true);
    QTRY_VERIFY(scene.blur()->isVisible());
    int blurred = sharp;
    QTRY_VERIFY2(
        (blurred = stripeContrast(scene.ui.view().grabWindow(), 250)) * 3 <
            sharp,
        qPrintable(QStringLiteral("%1 against %2").arg(blurred).arg(sharp)));
    scene.ui.shot(QStringLiteral("blurred"));
  }

  // The blur shows what is behind, softened, not the panel's grey alone
  // (2026-11-23: the drawers' glass drew nothing behind it, which the
  // contrast above took for a blur).
  void theBlurShowsWhatIsBehind() {
    Scene scene;
    QVERIFY(scene.open());
    if (!scene.ui.drawsShaders()) {
      QSKIP("No shaders offscreen (software scene graph): QT_QPA_PLATFORM=xcb");
    }
    QTRY_VERIFY(scene.blur()->isVisible());
    int red = 0;
    QTRY_VERIFY2((red = redness(scene.ui.view().grabWindow())) > 8,
                 qPrintable(QString::number(red)));
    // As a drawer comes: the blur switched off and on again, and the panel
    // gone and back (a closed drawer isn't blurred; opening it starts the
    // blur afresh).
    scene.prefs.setGlassBlur(false);
    QTRY_VERIFY(!scene.blur()->isVisible());
    scene.prefs.setGlassBlur(true);
    QTRY_VERIFY2((red = redness(scene.ui.view().grabWindow())) > 8,
                 qPrintable(QStringLiteral("blur again: %1").arg(red)));
    scene.root->setProperty("panelShown", 0.0);
    QTRY_VERIFY(!scene.blur()->isVisible());
    scene.root->setProperty("panelShown", 1.0);
    QTRY_VERIFY2((red = redness(scene.ui.view().grabWindow())) > 8,
                 qPrintable(QStringLiteral("shown again: %1").arg(red)));
    // The glass panels switched off and on again in Settings (the user,
    // 2026-11-23: "se você desabilitar os painéis de vidro e habilitar de
    // novo eles perdem a transparência depois só reiniciando o app").
    scene.prefs.setGlass(false);
    QTRY_VERIFY(!scene.blur()->isVisible());
    scene.prefs.setGlass(true);
    QTRY_VERIFY(scene.blur()->isVisible());
    QTRY_VERIFY2((red = redness(scene.ui.view().grabWindow())) > 8,
                 qPrintable(QStringLiteral("glass again: %1").arg(red)));
  }

  // The slider's transparency (Settings → Appearance): more of it, more of
  // what is behind shows through.
  void theTransparencyLetsMoreThrough() {
    Scene scene;
    QVERIFY(scene.open());
    if (!scene.ui.drawsShaders()) {
      QSKIP("No shaders offscreen (software scene graph): QT_QPA_PLATFORM=xcb");
    }
    QTRY_VERIFY(scene.blur()->isVisible());
    scene.prefs.setGlassTransparency(0.1);
    int low = 0;
    QTRY_VERIFY2((low = redness(scene.ui.view().grabWindow())) > 0,
                 qPrintable(QString::number(low)));
    scene.prefs.setGlassTransparency(0.7);
    int high = 0;
    QTRY_VERIFY2(
        (high = redness(scene.ui.view().grabWindow())) > low + 10,
        qPrintable(QStringLiteral("%1 against %2").arg(high).arg(low)));
    scene.ui.shot(QStringLiteral("transparent"));
  }

  // The blur's switch off: the glass stays, without the blur.
  void blurOffKeepsTheGlass() {
    Scene scene;
    QVERIFY(scene.open());
    scene.prefs.setGlassBlur(false);
    QTRY_VERIFY(!scene.blur()->isVisible());
    QVERIFY(scene.sheen()->isVisible());
  }

  // The light's switch off (the user, 2026-12-20: "Cria um toggle para
  // desligar esse efeito de iluminação também"): the lamp's light, the
  // sheen and the lit edges go; the blur and the frosting stay. On again,
  // they come back.
  void lightOffKeepsTheBlurAndTheFrost() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.corner());
    QVERIFY(scene.topEdge());
    QVERIFY(scene.sideEdge());
    QVERIFY(scene.grain());
    QTRY_VERIFY(scene.sheen()->isVisible());
    QVERIFY(scene.topEdge()->isVisible());
    QVERIFY(scene.sideEdge()->isVisible());
    scene.prefs.setGlassLight(false);
    QTRY_VERIFY(!scene.sheen()->isVisible());
    QVERIFY(!scene.corner()->isVisible());
    QVERIFY(!scene.topEdge()->isVisible());
    QVERIFY(!scene.sideEdge()->isVisible());
    QVERIFY(scene.blur()->isVisible());
    QVERIFY(scene.grain()->isVisible());
    scene.ui.shot(QStringLiteral("light-off"));
    scene.prefs.setGlassLight(true);
    QTRY_VERIFY(scene.sheen()->isVisible());
    QVERIFY(scene.topEdge()->isVisible());
    QVERIFY(scene.sideEdge()->isVisible());
  }

  // The glass off: no blur, no sheen, the opaque surface.
  void glassOffIsOpaque() {
    Scene scene;
    QVERIFY(scene.open());
    scene.prefs.setGlass(false);
    QTRY_VERIFY(!scene.blur()->isVisible());
    QVERIFY(!scene.sheen()->isVisible());
    scene.ui.shot(QStringLiteral("opaque"));
  }

  // A panel gone (its exit over): its blur stops, nothing left behind; so
  // does a bar's shadow with its bar.
  void theExitTakesTheEffectsAlong() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.blur()->isVisible());
    scene.root->setProperty("panelShown", 0.0);
    QTRY_VERIFY(!scene.blur()->isVisible());
    QQuickItem* bar = scene.ui.find(QStringLiteral("barShadow"));
    QVERIFY(bar);
    QVERIFY(bar->isVisible());
    scene.root->setProperty("barShown", 0.0);
    QTRY_VERIFY(!bar->isVisible());
  }

  // A bar's shadow fades smoothly downward (the user, 2026-11-20: "suaviza
  // as sombras, estão com um aspecto de escada"): over the red stripe under
  // it, each row a little lighter than the one above, never darker, from
  // deep at its top to almost nothing at its bottom.
  void theBarShadowFadesSmoothly() {
    Scene scene;
    QVERIFY(scene.open());
    if (!scene.ui.drawsShaders()) {
      QSKIP("No shaders offscreen (software scene graph): QT_QPA_PLATFORM=xcb");
    }
    const QImage image = scene.ui.view().grabWindow();
    QVERIFY(!image.isNull());
    const qreal ratio = image.devicePixelRatio();
    const int x = static_cast<int>(90 * ratio);
    const int top = static_cast<int>(400 * ratio);
    const int bottom = static_cast<int>(413 * ratio);
    int last = lightness(image, x, top);
    const int first = last;
    for (int y = top + 1; y <= bottom; ++y) {
      const int now = lightness(image, x, y);
      QVERIFY2(
          now >= last,
          qPrintable(
              QStringLiteral("row %1: %2 after %3").arg(y).arg(now).arg(last)));
      last = now;
    }
    const int stripe = lightness(image, x, static_cast<int>(418 * ratio));
    QVERIFY2(first < stripe - 30 && last > stripe - 15,
             qPrintable(
                 QStringLiteral("%1 %2 %3").arg(first).arg(last).arg(stripe)));
  }

  // The depth deepens away from the lamp (Lamp: the top right corner,
  // 2026-11-28): over white, the left is darker than the right.
  void theShadeDeepensAwayFromTheLamp() {
    Scene scene;
    QVERIFY(scene.open());
    const QImage image = scene.ui.view().grabWindow();
    QVERIFY(!image.isNull());
    const qreal ratio = image.devicePixelRatio();
    const int y = static_cast<int>(650 * ratio);
    const int left = lightness(image, static_cast<int>(4 * ratio), y);
    const int middle = lightness(image, static_cast<int>(180 * ratio), y);
    const int right = lightness(image, static_cast<int>(355 * ratio), y);
    QVERIFY2(right > middle && middle > left,
             qPrintable(
                 QStringLiteral("%1 %2 %3").arg(left).arg(middle).arg(right)));
  }

  // The glass is lit from the lamp: its lit side edge is the right one,
  // and the sheen and the light start at its top right corner.
  void theGlassIsLitFromTheLamp() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* glass = scene.ui.find(QStringLiteral("glass"));
    QVERIFY(glass);
    QQuickItem* edge =
        UiHarness::inside(glass, QStringLiteral("glassSideEdge"));
    QVERIFY(edge);
    QTRY_VERIFY(edge->isVisible());
    QCOMPARE(edge->x(), glass->width() - 1);
    const QObject* sheen = glass->property("sheenLight").value<QObject*>();
    QVERIFY(sheen);
    QCOMPARE(sheen->property("start").toPointF(), QPointF(glass->width(), 0));
    const QPointF end = sheen->property("end").toPointF();
    QVERIFY(end.x() < glass->width());
    QVERIFY(end.y() > 0);
  }
};

QTEST_MAIN(TestUiGlass)
#include "tst_ui_glass.moc"
