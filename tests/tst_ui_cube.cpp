// SPDX-License-Identifier: BSD-3-Clause

#include <QClipboard>
#include <QColor>
#include <QGuiApplication>
#include <QImage>
#include <QPoint>
#include <QPointF>
#include <QPointingDevice>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <vector>

#include "appinfo.h"
#include "cubeview.h"
#include "preferences.h"
#include "uiharness.h"

using owl::presentation::demo::CubeView;
using owl::presentation::ui::AppInfo;

namespace {

// The technical info and the demo it opens, as UiMain has them.
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    property alias sections: info.extra\n"
    "    function openInfo() { info.open() }\n"
    "    InfoWindow {\n"
    "        id: info\n"
    "        objectName: \"appInfoWindow\"\n"
    "        heading: \"Technical info\"\n"
    "        alone: true\n"
    "        onDemoHeld: cube.open()\n"
    "    }\n"
    "    CubeWindow { id: cube }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};
  UiHarness ui;
  QQuickItem* root = nullptr;
  std::unique_ptr<QPointingDevice> screen{QTest::createTouchDevice()};

  bool openInfo() {
    root = ui.loadInline(
        kScene, {{QStringLiteral("sections"),
                  QVariant::fromValue(AppInfo::sectionsOf(
                      {QStringLiteral("graphics: OpenGL ES 3.2, Vulkan 1.1.0"),
                       QStringLiteral("phone: OPPO CPH2727")}))}});
    if (root == nullptr || !QTest::qWaitForWindowExposed(&ui.view())) {
      return false;
    }
    QMetaObject::invokeMethod(root, "openInfo");
    return QTest::qWaitFor([this] {
      return info()->property("opened").toBool() && row("OpenGL ES");
    });
  }
  bool openCube() {
    if (!openInfo()) return false;
    ui.hold(row("OpenGL ES"));
    return QTest::qWaitFor([this] {
      return window()->property("opened").toBool() && cube() != nullptr;
    });
  }

  QObject* info() const {
    return root->findChild<QObject*>(QStringLiteral("appInfoWindow"));
  }
  QObject* window() const {
    return root->findChild<QObject*>(QStringLiteral("cubeWindow"));
  }
  CubeView* cube() const {
    return qobject_cast<CubeView*>(ui.find(QStringLiteral("cubeView")));
  }
  /** The info's line whose value has words in it. */
  QQuickItem* row(const char* words) const {
    for (int section = 100; section < 110; ++section) {
      for (int line = 0; line < 10; ++line) {
        const QString at = QStringLiteral("-%1-%2").arg(section).arg(line);
        const QQuickItem* value = ui.find(QStringLiteral("infoValue") + at);
        if (value && value->isVisible() &&
            value->property("text").toString().contains(QLatin1String(words))) {
          return ui.find(QStringLiteral("infoRow") + at);
        }
      }
    }
    return nullptr;
  }

  /** Two fingers from a and b to c and d, in small steps. */
  void pinch(QPoint a, QPoint b, QPoint c, QPoint d) {
    constexpr int kSteps = 20;
    QTest::touchEvent(&ui.view(), screen.get()).press(0, a).press(1, b);
    for (int step = 1; step <= kSteps; ++step) {
      QTest::qWait(5);
      QTest::touchEvent(&ui.view(), screen.get())
          .move(0, a + (c - a) * step / kSteps)
          .move(1, b + (d - b) * step / kSteps);
    }
    QTest::touchEvent(&ui.view(), screen.get()).release(0, c).release(1, d);
  }
};

}  // namespace

// The OpenGL ES demo (the user, 2026-12-24: "Cria uma demo dentro do app
// usando o GLS e o QML", "para acessar você tem que segurar onde diz lá nas
// informações do app OpenGL ES").
class TestUiCube : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() { QSettings().clear(); }

  void holdingOpenGlEsOpensIt() {
    Scene scene;
    QVERIFY(scene.openInfo());
    QVERIFY(!scene.window()->property("visible").toBool());
    // A tap copies, as on every line; so does another line's hold.
    scene.ui.tap(scene.row("OpenGL ES"));
    QVERIFY(QGuiApplication::clipboard()->text().contains(
        QStringLiteral("OpenGL ES 3.2")));
    scene.ui.hold(scene.row("OPPO"));
    QTRY_COMPARE(QGuiApplication::clipboard()->text(),
                 QStringLiteral("OPPO CPH2727"));
    QVERIFY(!scene.window()->property("visible").toBool());

    scene.ui.hold(scene.row("OpenGL ES"));
    QTRY_VERIFY(scene.window()->property("opened").toBool());
    QVERIFY(scene.cube());
    // The whole window is the cube's.
    QCOMPARE(scene.cube()->size().toSize(), scene.ui.view().size());
  }

  void aFingerTurnsIt() {
    Scene scene;
    QVERIFY(scene.openCube());
    const auto front = [&] {
      return scene.cube()->world().turned().rotatedVector({0, 0, 1});
    };
    // Offscreen no frame is drawn, and time doesn't go by: it is told to.
    const auto before = front();
    scene.ui.press(scene.cube());
    scene.cube()->advance(0.016);
    scene.ui.slide({60, 0});
    scene.cube()->advance(0.016);
    QCOMPARE_GT((front() - before).x(), 0.1F);
    scene.ui.lift();
    QTRY_VERIFY(!scene.ui.find(QStringLiteral("cubeHint"))->isVisible());
  }

  void aPinchBringsItCloser() {
    Scene scene;
    QVERIFY(scene.openCube());
    const float before = scene.cube()->world().distance();
    scene.pinch({160, 400}, {200, 400}, {100, 400}, {260, 400});
    const float closer = scene.cube()->world().distance();
    QCOMPARE_LT(closer, before * 0.8F);
    scene.pinch({60, 400}, {300, 400}, {150, 400}, {210, 400});
    QCOMPARE_GT(scene.cube()->world().distance(), closer * 1.5F);
  }

  void theXAndBackCloseIt() {
    Scene scene;
    QVERIFY(scene.openCube());
    scene.ui.tap(scene.ui.find(QStringLiteral("cubeClose")));
    QTRY_VERIFY(!scene.window()->property("visible").toBool());
    // Closed, it keeps nothing.
    QTRY_VERIFY(!scene.cube());
    QVERIFY(scene.info()->property("opened").toBool());
    scene.ui.hold(scene.row("OpenGL ES"));
    QTRY_VERIFY(scene.window()->property("opened").toBool());
    QTest::keyClick(&scene.ui.view(), Qt::Key_Escape);
    QTRY_VERIFY(!scene.window()->property("visible").toBool());
    QVERIFY(scene.info()->property("opened").toBool());
  }

  // Without GLES it says so; with it there is the place, the stone in its
  // light, and confetti that falls.
  void itIsDrawn() {
    Scene scene;
    QVERIFY(scene.openCube());
    if (!scene.ui.drawsShaders()) {
      QVERIFY(!scene.cube()->drawn());
      QVERIFY(scene.ui.find(QStringLiteral("cubeBroken"))->isVisible());
      QSKIP("No GLES offscreen (software scene graph): QT_QPA_PLATFORM=xcb");
    }
    QTRY_VERIFY_WITH_TIMEOUT(scene.cube()->ready(), 20000);
    QVERIFY(scene.cube()->drawn());
    // How far apart two pictures are there, 0 to 1, over a square of 40 dp:
    // the median, so that a piece of confetti passing by counts for nothing.
    const auto apart = [&](const QImage& a, const QImage& b, QPointF at) {
      const int side = qRound(20 * a.devicePixelRatio());
      const QPoint middle(qRound(at.x() * a.width()),
                          qRound(at.y() * a.height()));
      std::vector<double> each;
      for (int dy = -side; dy < side; ++dy) {
        for (int dx = -side; dx < side; ++dx) {
          const QColor one = a.pixelColor(middle + QPoint(dx, dy));
          const QColor other = b.pixelColor(middle + QPoint(dx, dy));
          each.push_back((std::abs(one.redF() - other.redF()) +
                          std::abs(one.greenF() - other.greenF()) +
                          std::abs(one.blueF() - other.blueF())) /
                         3);
        }
      }
      const auto half = each.begin() + std::ssize(each) / 2;
      std::ranges::nth_element(each, half);
      return *half;
    };
    constexpr QPointF kMiddle(0.5, 0.5);
    constexpr QPointF kCorner(0.15, 0.9);
    // First the stone; it opens in glass.
    QVERIFY(scene.cube()->glass());
    scene.ui.tap(scene.ui.find(QStringLiteral("cubeMaterial")));
    QVERIFY(!scene.cube()->glass());
    // By day and by night.
    if (scene.cube()->night()) {
      scene.ui.tap(scene.ui.find(QStringLiteral("cubePlace")));
      QTRY_VERIFY(!scene.cube()->night());
    }
    QTest::qWait(3000);  // The day is read, and some confetti lands.
    scene.ui.shot(QStringLiteral("day"));
    const QImage day = scene.ui.view().grabWindow();
    scene.ui.tap(scene.ui.find(QStringLiteral("cubePlace")));
    QVERIFY(scene.cube()->night());
    QTRY_VERIFY_WITH_TIMEOUT(
        apart(day, scene.ui.view().grabWindow(), kCorner) > 0.03, 20000);
    scene.ui.shot(QStringLiteral("night"));
    // Closer, the stone comes where the place showed, and the place stays.
    const QImage far = scene.ui.view().grabWindow();
    scene.pinch({160, 400}, {200, 400}, {80, 400}, {280, 400});
    QTest::qWait(200);
    const QImage close = scene.ui.view().grabWindow();
    scene.ui.shot(QStringLiteral("close"));
    QCOMPARE_GT(apart(far, close, {0.5, 0.66}), 0.01);
    QCOMPARE_LT(apart(far, close, kCorner), 0.003);
    // Glass shows the place through it, and is no window either.
    scene.ui.tap(scene.ui.find(QStringLiteral("cubeMaterial")));
    QVERIFY(scene.cube()->glass());
    QTest::qWait(200);
    scene.ui.shot(QStringLiteral("glass"));
    QCOMPARE_GT(apart(close, scene.ui.view().grabWindow(), kMiddle), 0.01);
    // The cube turns by itself, under the confetti.
    QTRY_VERIFY(apart(close, scene.ui.view().grabWindow(), kMiddle) > 0.01);
  }
};

QTEST_MAIN(TestUiCube)
#include "tst_ui_cube.moc"
