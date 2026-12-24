// SPDX-License-Identifier: BSD-3-Clause

#include <QObject>
#include <QTest>
#include <atomic>
#include <cmath>
#include <thread>

#include "framestats.h"

// How many frames a video shows and loses (src/media/stats/framestats.h):
// FFmpeg's thread hands them over, the window takes the newest.
using owl::media::stats::FrameStats;

namespace {

constexpr qint64 kMs = 1'000'000;  // In ns.

/** Plays frames of a video at fps, the window drawing after each. */
struct Player {
  FrameStats& stats;
  double fps;
  qint64 now = 0;
  qint64 frame = 0;

  qint64 startUs() const {
    return std::llround(static_cast<double>(frame) * 1e6 / fps);
  }
  /** One frame handed over; the clock goes on by its time. */
  void decode() {
    stats.decoded(startUs());
    ++frame;
  }
  void wait() { now += std::llround(1e9 / fps); }
  void play(int frames) {
    for (int i = 0; i < frames; ++i) {
      decode();
      stats.synced(now + kMs);
      wait();
    }
  }
};

}  // namespace

class TestFrameStats : public QObject {
  Q_OBJECT

 private slots:
  void everyFrameDrawn() {
    FrameStats stats;
    stats.setPlaying(true);
    Player video{stats, 30};
    video.play(90);
    const FrameStats::Counts counts = stats.counts(video.now);
    QCOMPARE(counts.decoded, 90);
    QCOMPARE(counts.lost, 0);
    QVERIFY2(std::abs(counts.fps - 30) < 0.1,
             qPrintable(QString::number(counts.fps)));
  }

  // The window was busy: two frames came before it drew, and one is lost.
  void aFrameReplacedBeforeItIsDrawnIsLost() {
    FrameStats stats;
    stats.setPlaying(true);
    Player video{stats, 60};
    video.play(60);
    video.decode();
    video.wait();
    video.decode();
    video.wait();
    video.decode();
    stats.synced(video.now);
    const FrameStats::Counts counts = stats.counts(video.now);
    QCOMPARE(counts.decoded, 63);
    QCOMPARE(counts.lost, 2);
  }

  // A seek throws away what was on its way: nothing was lost by the phone.
  void aSeekLosesNothing_data() {
    QTest::addColumn<qint64>("to");
    QTest::newRow("back") << qint64{0};
    QTest::newRow("ahead") << qint64{60'000'000};
    QTest::newRow("the same frame") << qint64{1'000'000};
  }
  void aSeekLosesNothing() {
    QFETCH(qint64, to);
    FrameStats stats;
    stats.setPlaying(true);
    stats.decoded(1'000'000);
    stats.decoded(to);
    stats.synced(2 * kMs);
    QCOMPARE(stats.counts(2 * kMs).lost, 0);
  }

  // Frames that don't say their place still count.
  void framesWithoutAPlace() {
    FrameStats stats;
    stats.setPlaying(true);
    stats.decoded(-1);
    stats.decoded(-1);
    stats.synced(2 * kMs);
    QCOMPARE(stats.counts(2 * kMs).lost, 1);
  }

  // The window draws for other reasons too (a menu, the seek bar).
  void aDrawWithoutANewFrameIsNothing() {
    FrameStats stats;
    stats.setPlaying(true);
    Player video{stats, 30};
    for (int i = 0; i < 31; ++i) {
      video.decode();
      for (int draw = 0; draw < 3; ++draw) stats.synced(video.now + draw * kMs);
      video.wait();
    }
    QCOMPARE(stats.graph().count, 30);
    QVERIFY(std::abs(stats.counts(video.now).fps - 30) < 0.1);
  }

  // Paused for a minute: no frame of a minute, no loss, the counts kept.
  void aPauseIsNotASlowFrame() {
    FrameStats stats;
    stats.setPlaying(true);
    Player video{stats, 30};
    video.play(30);
    stats.setPlaying(false);
    QCOMPARE(stats.counts(video.now).fps, 0.0);
    // Seeking while it is paused shows frames, which aren't counted.
    stats.decoded(0);
    stats.decoded(33'333);
    stats.synced(video.now);
    video.now += 60'000 * kMs;
    stats.setPlaying(true);
    video.play(30);
    const FrameStats::Counts counts = stats.counts(video.now);
    QCOMPARE(counts.decoded, 60);
    QCOMPARE(counts.lost, 0);
    const FrameStats::Graph graph = stats.graph();
    QCOMPARE(graph.count, 58);
    for (int i = 0; i < graph.count; ++i)
      QVERIFY(graph.ms[static_cast<std::size_t>(i)] < 34);
  }

  // The video hangs: the rate falls instead of keeping its last value.
  void aHangShowsAtOnce() {
    FrameStats stats;
    stats.setPlaying(true);
    Player video{stats, 60};
    video.play(60);
    QVERIFY(stats.counts(video.now).fps > 59);
    QVERIFY(stats.counts(video.now + 500 * kMs).fps < 33);
    QVERIFY(stats.counts(video.now + 5000 * kMs).fps < 1);
  }

  void theGraphKeepsTheNewest() {
    FrameStats stats;
    stats.setPlaying(true);
    stats.setTarget(1000.0 / 60, 1000.0 / 60);
    Player video{stats, 60};
    video.play(FrameStats::kKept * 2);
    video.now += 50 * kMs;  // A stall, then the frame it held.
    video.play(1);
    const FrameStats::Graph graph = stats.graph();
    QCOMPARE(graph.count, FrameStats::kKept);
    QVERIFY(std::abs(graph.target_ms - 16.67F) < 0.01F);
    QVERIFY(std::abs(graph.ms.front() - 16.67F) < 0.1F);
    QVERIFY(std::abs(graph.ms.back() - 66.67F) < 0.1F);
  }

  // A frame stays for whole refreshes: only one more than it needs is late.
  void lateIsARefreshTooMany_data() {
    QTest::addColumn<double>("fps");
    QTest::addColumn<double>("hz");
    QTest::addColumn<double>("on_time_ms");
    QTest::addColumn<double>("late_ms");
    constexpr double k60 = 1000.0 / 60;
    constexpr double k90 = 1000.0 / 90;
    QTest::newRow("60 on 60") << 60.0 << 60.0 << k60 << 2 * k60;
    QTest::newRow("59.94 on 60") << 59.94 << 60.0 << k60 << 2 * k60;
    QTest::newRow("24 on 60") << 24.0 << 60.0 << 3 * k60 << 4 * k60;
    QTest::newRow("30 on 60") << 30.0 << 60.0 << 2 * k60 << 3 * k60;
    QTest::newRow("60 on 90") << 60.0 << 90.0 << 2 * k90 << 3 * k90;
    QTest::newRow("a screen that doesn't say") << 60.0 << 0.0 << k60 << 2 * k60;
  }
  void lateIsARefreshTooMany() {
    QFETCH(double, fps);
    QFETCH(double, hz);
    QFETCH(double, on_time_ms);
    QFETCH(double, late_ms);
    FrameStats stats;
    stats.setTarget(1000 / fps, hz > 0 ? 1000 / hz : 0);
    const double limit = static_cast<double>(stats.graph().late_ms);
    QVERIFY2(on_time_ms < limit, qPrintable(QString::number(limit)));
    QVERIFY2(late_ms > limit, qPrintable(QString::number(limit)));
    // A rate the file doesn't say: nothing is late.
    stats.setTarget(0, 1000.0 / 60);
    QCOMPARE(stats.graph().late_ms, 0);
  }

  void anotherVideoStartsFromZero() {
    FrameStats stats;
    stats.setPlaying(true);
    Player video{stats, 30};
    video.play(30);
    video.decode();
    stats.restart();
    QCOMPARE(stats.counts(video.now), FrameStats::Counts{});
    QCOMPARE(stats.graph().count, 0);
    // The other video's first frame doesn't replace this one's last.
    stats.decoded(0);
    QCOMPARE(stats.counts(video.now).lost, 0);
  }

  // FFmpeg's thread, the render thread and the GUI thread at once.
  void threeThreads() {
    constexpr int kFrames = 20'000;
    FrameStats stats;
    stats.setPlaying(true);
    std::atomic<bool> done = false;
    std::thread window([&] {
      qint64 now = 0;
      while (!done) stats.synced(++now);
    });
    std::thread reader([&] {
      while (!done) {
        const FrameStats::Counts counts = stats.counts(0);
        if (counts.lost > counts.decoded) qFatal("more lost than decoded");
        if (stats.graph().count > FrameStats::kKept) qFatal("past the ring");
      }
    });
    for (int i = 0; i < kFrames; ++i) stats.decoded(i * 1000);
    done = true;
    window.join();
    reader.join();
    QCOMPARE(stats.counts(0).decoded, kFrames);
    QVERIFY(stats.counts(0).lost < kFrames);
  }
};

QTEST_GUILESS_MAIN(TestFrameStats)
#include "tst_framestats.moc"
