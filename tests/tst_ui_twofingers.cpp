// SPDX-License-Identifier: BSD-3-Clause

#include <QPoint>
#include <QPointingDevice>
#include <QQuickItem>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <memory>

#include "uiharness.h"

// Two fingers on the video (PinchZoom.qml): apart, they zoom it (2026-10-18);
// together up or down, they set the brightness (the user, 2026-12-23: "usa 2
// dedos para cima ou para baixo, aí ele ajusta o brilho").
class TestUiTwoFingers : public QObject {
  Q_OBJECT

 private slots:
  void togetherUpOrDownIsNoZoom_data() {
    QTest::addColumn<int>("by");
    QTest::newRow("up") << -200;
    QTest::newRow("down") << 200;
  }

  void togetherUpOrDownIsNoZoom() {
    QFETCH(const int, by);
    UiHarness ui;
    QQuickItem* pinch = load(ui);
    QVERIFY(pinch);
    QSignalSpy started(pinch, SIGNAL(slideStarted()));
    QSignalSpy slid(pinch, SIGNAL(slid(double)));
    move(ui, {120, 400}, {240, 400}, {120, 400 + by}, {240, 400 + by});
    QCOMPARE(started.count(), 1);
    QVERIFY(slid.count() > 1);
    // Up is brighter.
    QCOMPARE(slid.last().first().toDouble() > 0, by < 0);
    QCOMPARE(pinch->property("zoom").toDouble(), 1.0);
  }

  void apartTheyZoom() {
    UiHarness ui;
    QQuickItem* pinch = load(ui);
    QVERIFY(pinch);
    QSignalSpy started(pinch, SIGNAL(slideStarted()));
    move(ui, {160, 400}, {200, 400}, {60, 400}, {300, 400});
    QVERIFY(pinch->property("zoom").toDouble() > 1.5);
    QCOMPARE(started.count(), 0);
    // Zoomed, two fingers together move the picture, as before.
    const double at = pinch->property("offsetY").toDouble();
    move(ui, {120, 400}, {240, 400}, {120, 500}, {240, 500});
    QCOMPARE(started.count(), 0);
    QVERIFY(pinch->property("offsetY").toDouble() > at);
  }

 private:
  static QQuickItem* load(UiHarness& ui) {
    QQuickItem* pinch =
        ui.load(QStringLiteral("Ui"), QStringLiteral("PinchZoom"), {});
    if (pinch) pinch->setSize(ui.view().size());
    return pinch;
  }

  /** Two fingers from a and b to c and d, in small steps. */
  void move(UiHarness& ui, QPoint a, QPoint b, QPoint c, QPoint d) {
    constexpr int kSteps = 20;
    QTest::touchEvent(&ui.view(), screen_.get()).press(0, a).press(1, b);
    for (int step = 1; step <= kSteps; ++step) {
      QTest::qWait(5);
      QTest::touchEvent(&ui.view(), screen_.get())
          .move(0, a + (c - a) * step / kSteps)
          .move(1, b + (d - b) * step / kSteps);
    }
    QTest::touchEvent(&ui.view(), screen_.get()).release(0, c).release(1, d);
    ui.shot(QStringLiteral("two-fingers"));
  }

  std::unique_ptr<QPointingDevice> screen_{QTest::createTouchDevice()};
};

QTEST_MAIN(TestUiTwoFingers)
#include "tst_ui_twofingers.moc"
