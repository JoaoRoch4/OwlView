// SPDX-License-Identifier: BSD-3-Clause

#include <QSignalSpy>
#include <QTest>

#include "previewrub.h"

namespace {

// A rub over a 300 px card, the video at t0 of duration (ms), the finger
// down at x 100.
void startAt(PreviewRub& rub, qint64 t0, qint64 duration) {
  rub.setSpan(300);
  rub.setDuration(duration);
  rub.setPosition(t0);
  rub.press(100);
}

}  // namespace

// A held thumbnail's video moved by the finger, the Image Board Helper's
// rub (holdRub, the user's request of 2026-11-16): how far the finger
// slides, not where it is, moves the video, the card's width spanning all
// of it, at most 2 min.
class TestPreviewRub : public QObject {
  Q_OBJECT

 private slots:
  // A resting finger trembles: within 8 px nothing moves.
  void aTrembleIsNoRub() {
    PreviewRub rub;
    startAt(rub, 10'000, 60'000);
    QSignalSpy begun(&rub, &PreviewRub::begun);
    rub.move(106);
    rub.move(94);
    QCOMPARE(begun.count(), 0);
    QVERIFY(!rub.active());
  }

  // Half the card to the right on a 60 s video: 30 s forward, from where
  // the video was when the rub began; the video waits paused (begun).
  void halfTheCardIsHalfTheVideo() {
    PreviewRub rub;
    startAt(rub, 10'000, 60'000);
    QSignalSpy begun(&rub, &PreviewRub::begun);
    QSignalSpy seek(&rub, &PreviewRub::seekRequested);
    rub.move(110);  // Past the tremble: the rub starts here.
    rub.move(260);  // 150 px more: half the card.
    QCOMPARE(begun.count(), 1);
    QVERIFY(rub.active());
    QCOMPARE(rub.target(), qint64{40'000});
    QVERIFY(!seek.isEmpty());
    QCOMPARE(seek.first().first().toLongLong(), qint64{10'000});
    // To the left goes back: 75 px left of where it began, 15 s.
    rub.move(35);
    QCOMPARE(rub.target(), qint64{0});
    rub.move(85);  // 25 px left: 5 s back.
    QCOMPARE(rub.target(), qint64{5'000});
  }

  // A long video: the whole card spans 2 min, not all of it.
  void aLongVideoSpansTwoMinutes() {
    PreviewRub rub;
    startAt(rub, 0, 600'000);
    rub.move(110);
    rub.move(410);
    QCOMPARE(rub.target(), qint64{120'000});
  }

  // Never before the start, nor at the very end.
  void theTargetStaysInTheVideo() {
    PreviewRub rub;
    startAt(rub, 5'000, 60'000);
    rub.move(90);
    rub.move(-500);
    QCOMPARE(rub.target(), qint64{0});
    rub.move(2'000);
    QCOMPARE(rub.target(), qint64{59'950});
  }

  // Seeks don't pile up: at most one per interval, the newest target last.
  void seeksAreThrottled() {
    PreviewRub rub;
    startAt(rub, 0, 60'000);
    QSignalSpy seek(&rub, &PreviewRub::seekRequested);
    rub.move(110);
    for (int x = 111; x <= 160; ++x) rub.move(x);
    QCOMPARE(seek.count(), 1);
    QTRY_COMPARE(seek.count(), 2);
    QCOMPARE(seek.last().first().toLongLong(), rub.target());
  }

  // The finger rests: the exact frame, and the video plays on from there;
  // the next slide starts from that place.
  void aRestPlaysOnFromTheTarget() {
    PreviewRub rub;
    startAt(rub, 0, 60'000);
    QSignalSpy rested(&rub, &PreviewRub::rested);
    rub.move(110);
    rub.move(160);  // 50 px: 10 s.
    QTRY_COMPARE(rested.count(), 1);
    QCOMPARE(rested.first().first().toLongLong(), qint64{10'000});
    QVERIFY(!rub.active());
    rub.setPosition(11'000);  // It played on a second.
    QSignalSpy begun(&rub, &PreviewRub::begun);
    rub.move(165);  // A tremble from where it rested.
    QCOMPARE(begun.count(), 0);
    rub.move(175);
    rub.move(205);  // 30 px more: 6 s.
    QCOMPARE(begun.count(), 1);
    QCOMPARE(rub.target(), qint64{17'000});
  }

  // Lifted mid-rub: the exact target, no rest after.
  void aLiftMidRubKeepsTheTarget() {
    PreviewRub rub;
    startAt(rub, 0, 60'000);
    QSignalSpy lifted(&rub, &PreviewRub::lifted);
    QSignalSpy rested(&rub, &PreviewRub::rested);
    rub.move(110);
    rub.move(160);
    rub.lift();
    QCOMPARE(lifted.count(), 1);
    QCOMPARE(lifted.first().first().toLongLong(), qint64{10'000});
    QVERIFY(!rub.active());
    QTest::qWait(400);
    QCOMPARE(rested.count(), 0);
  }

  // Nothing to move before the video says how long it is.
  void noDurationNoRub() {
    PreviewRub rub;
    startAt(rub, 0, 0);
    QSignalSpy begun(&rub, &PreviewRub::begun);
    rub.move(200);
    QCOMPARE(begun.count(), 0);
  }
};

QTEST_GUILESS_MAIN(TestPreviewRub)
#include "tst_previewrub.moc"
