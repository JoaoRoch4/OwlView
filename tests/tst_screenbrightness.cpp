// SPDX-License-Identifier: BSD-3-Clause

#include <QSignalSpy>
#include <QTest>
#include <atomic>

#include "screenbrightness.h"

using owl::android::screen::ScreenBrightness;

// Two fingers up or down on the video: the screen's light (the user,
// 2026-12-23).
class TestScreenBrightness : public QObject {
  Q_OBJECT

 private slots:
  void init() {
    light = 0.25;
    writes = 0;
  }

  // From the light of now (a quarter is half way to the eye), up by the
  // part of the range the fingers went, and never past the ends.
  void itFollowsTheFingers() {
    ScreenBrightness screen(&read, &write);
    screen.begin();
    screen.slide(0.2);
    QTRY_COMPARE(screen.level(), 0.7);
    QCOMPARE(light.load(), ScreenBrightness::lightOf(0.7));
    screen.slide(-0.1);
    QCOMPARE(screen.level(), 0.4);
    screen.slide(3);
    QCOMPARE(light.load(), 1.0);
    screen.slide(-3);
    QCOMPARE(light.load(), 0.0);
  }

  // The next time it starts where Android says the screen is.
  void theNextSlideStartsFromTheLightOfThen() {
    ScreenBrightness screen(&read, &write);
    screen.begin();
    screen.slide(0.2);
    QTRY_COMPARE(screen.level(), 0.7);
    light = 0.04;  // The user moved Android's slider.
    screen.begin();
    screen.slide(0.1);
    QTRY_COMPARE(screen.level(), 0.3);
  }

  // Fingers down and up again without going anywhere change nothing.
  void stillFingersLeaveItAlone() {
    ScreenBrightness screen(&read, &write);
    QSignalSpy changed(&screen, &ScreenBrightness::levelChanged);
    screen.begin();
    screen.slide(0);
    QTest::qWait(50);
    QCOMPARE(writes.load(), 0);
    QCOMPARE(changed.count(), 0);
  }

  // Moves within one hundredth don't reach Android.
  void onlyAStepReachesAndroid() {
    ScreenBrightness screen(&read, &write);
    screen.begin();
    screen.slide(0.1);
    QTRY_COMPARE(writes.load(), 1);
    screen.slide(0.101);
    screen.slide(0.102);
    QCOMPARE(writes.load(), 1);
  }

 private:
  static inline std::atomic<double> light = 0;
  static inline std::atomic<int> writes = 0;
  static double read() { return light; }
  static void write(double to) {
    light = to;
    ++writes;
  }
};

QTEST_GUILESS_MAIN(TestScreenBrightness)
#include "tst_screenbrightness.moc"
