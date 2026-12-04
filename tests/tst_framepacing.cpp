// SPDX-License-Identifier: BSD-3-Clause

#include <QList>
#include <QTest>
#include <limits>

#include "framepacing.h"

namespace {

// Displays' modes as Android lists them (the app reads the phone's own).
const QList<double> kNinety{60, 90};
const QList<double> kOneTwenty{60, 90, 120};

}  // namespace

class TestFramePacing : public QObject {
  Q_OBJECT

 private slots:
  // The work a frame may take: one refresh of the screen; 60 Hz's while the
  // screen says nothing.
  void aFramesBudgetIsOneRefresh() {
    QCOMPARE(owl::media::playback::framepacing::frameBudgetNs(90),
             qint64{11'111'111});
    QCOMPARE(owl::media::playback::framepacing::frameBudgetNs(60),
             qint64{16'666'666});
    QCOMPARE(owl::media::playback::framepacing::frameBudgetNs(0),
             qint64{16'666'666});
    QCOMPARE(owl::media::playback::framepacing::frameBudgetNs(-1),
             qint64{16'666'666});
  }

  // The highest rate that is a whole multiple of the video's: every frame
  // shows for the same number of refreshes.
  void theHighestWholeMultiple() {
    QCOMPARE(owl::media::playback::framepacing::refreshRateFor(30, kNinety),
             90.0);
    QCOMPARE(owl::media::playback::framepacing::refreshRateFor(29.97, kNinety),
             90.0);
    QCOMPARE(owl::media::playback::framepacing::refreshRateFor(60, kNinety),
             60.0);
    QCOMPARE(owl::media::playback::framepacing::refreshRateFor(59.94, kNinety),
             60.0);
    QCOMPARE(owl::media::playback::framepacing::refreshRateFor(30, kOneTwenty),
             120.0);
    QCOMPARE(
        owl::media::playback::framepacing::refreshRateFor(23.976, kOneTwenty),
        120.0);
    // None fits: no preference.
    QCOMPARE(owl::media::playback::framepacing::refreshRateFor(24, kNinety),
             0.0);
    QCOMPARE(owl::media::playback::framepacing::refreshRateFor(25, kNinety),
             0.0);
  }

  // The Info card's: refreshes per frame, when whole.
  void refreshesPerFrame() {
    QCOMPARE(owl::media::playback::framepacing::refreshesPerFrame(90, 30), 3);
    QCOMPARE(owl::media::playback::framepacing::refreshesPerFrame(90, 29.97),
             3);
    QCOMPARE(owl::media::playback::framepacing::refreshesPerFrame(60, 60), 1);
    QCOMPARE(owl::media::playback::framepacing::refreshesPerFrame(90, 24), 0);
    QCOMPARE(owl::media::playback::framepacing::refreshesPerFrame(90, 120), 0);
    QCOMPARE(owl::media::playback::framepacing::refreshesPerFrame(0, 30), 0);
    QCOMPARE(owl::media::playback::framepacing::refreshesPerFrame(90, 0), 0);
  }

  // Full screen, a video whose shape is the screen's but for a sliver fills
  // it, cropping that sliver (2560x1080 on the phone's 1604x720, the user's
  // request of 2026-11-16); one further off keeps its bars.
  void aNearlySameShapeFillsTheScreen() {
    const double screen = 1604.0 / 720;
    QVERIFY(
        owl::media::playback::framepacing::cropsToFill(2560.0 / 1080, screen));
    QVERIFY(owl::media::playback::framepacing::cropsToFill(screen, screen));
    QVERIFY(owl::media::playback::framepacing::cropsToFill(2.0, screen));
    QVERIFY(!owl::media::playback::framepacing::cropsToFill(16.0 / 9, screen));
    QVERIFY(!owl::media::playback::framepacing::cropsToFill(4.0 / 3, screen));
    QVERIFY(!owl::media::playback::framepacing::cropsToFill(9.0 / 16, screen));
    QVERIFY(!owl::media::playback::framepacing::cropsToFill(0, screen));
    QVERIFY(!owl::media::playback::framepacing::cropsToFill(2.37, 0));
  }

  // The user's choice of how full screen fills (2026-11-25): the whole
  // video never cropped, the near-shape rule, or always filled.
  void fillModes() {
    using owl::media::playback::framepacing::FillMode;
    const double screen = 1604.0 / 720;
    QVERIFY(!owl::media::playback::framepacing::cropsToFill(
        2560.0 / 1080, screen, FillMode::kWhole));
    QVERIFY(!owl::media::playback::framepacing::cropsToFill(screen, screen,
                                                            FillMode::kWhole));
    QVERIFY(owl::media::playback::framepacing::cropsToFill(
        2560.0 / 1080, screen, FillMode::kNearShape));
    QVERIFY(!owl::media::playback::framepacing::cropsToFill(
        16.0 / 9, screen, FillMode::kNearShape));
    QVERIFY(owl::media::playback::framepacing::cropsToFill(16.0 / 9, screen,
                                                           FillMode::kAlways));
    QVERIFY(owl::media::playback::framepacing::cropsToFill(9.0 / 16, screen,
                                                           FillMode::kAlways));
    QVERIFY(!owl::media::playback::framepacing::cropsToFill(0, screen,
                                                            FillMode::kAlways));
    QVERIFY(!owl::media::playback::framepacing::cropsToFill(2.37, 0,
                                                            FillMode::kAlways));
  }

  // No real rate (unknown, a broken file's timebase) or no modes known.
  void nothingToMatch() {
    QCOMPARE(owl::media::playback::framepacing::refreshRateFor(0, kNinety),
             0.0);
    QCOMPARE(owl::media::playback::framepacing::refreshRateFor(-5, kNinety),
             0.0);
    QCOMPARE(owl::media::playback::framepacing::refreshRateFor(1000, kNinety),
             0.0);
    QCOMPARE(owl::media::playback::framepacing::refreshRateFor(
                 std::numeric_limits<double>::quiet_NaN(), kNinety),
             0.0);
    QCOMPARE(owl::media::playback::framepacing::refreshRateFor(30, {}), 0.0);
  }

  // The user's rules: the interface at the phone's own rate (0, Android's
  // choice); the video alone on screen, or a thumbnail's preview, at its.
  void theScreensRate() {
    // A 60 fps video, alone: 60 Hz; the interface over it: the phone's.
    QCOMPARE(
        owl::media::playback::framepacing::screenRateFor(60, true, 0, kNinety),
        60.0);
    QCOMPARE(
        owl::media::playback::framepacing::screenRateFor(60, false, 0, kNinety),
        0.0);
    // A preview plays at its rate, the interface around it or not.
    QCOMPARE(
        owl::media::playback::framepacing::screenRateFor(0, false, 60, kNinety),
        60.0);
    QCOMPARE(
        owl::media::playback::framepacing::screenRateFor(30, true, 60, kNinety),
        60.0);
    // Nothing plays.
    QCOMPARE(
        owl::media::playback::framepacing::screenRateFor(0, false, 0, kNinety),
        0.0);
    QCOMPARE(
        owl::media::playback::framepacing::screenRateFor(0, true, 0, kNinety),
        0.0);
  }
};

QTEST_GUILESS_MAIN(TestFramePacing)
#include "tst_framepacing.moc"
