// SPDX-License-Identifier: BSD-3-Clause

#include <QSignalSpy>
#include <QTest>

#include "previewrub.h"

namespace {

// A rub over a 300 px card, the video at t0 of duration (ms), the finger
// down at x 100.
void startAt(owl::media::thumbs::PreviewRub& rub, qint64 t0, qint64 duration) {
  rub.setSpan(300);
  rub.setDuration(duration);
  rub.setPosition(t0);
  rub.press(100);
}

}  // namespace

// A held thumbnail's video moved by the finger, the Image Board Helper's
// rub (holdRub, the user's request of 2026-11-16), with the sensitivity of
// 2026-11-18 (the user: "proporcional ao dedo em relação ao fim da
// thumbnail e à duração do vídeo"): from where a slide starts, the card's
// right edge is the video's end and its left edge the start, whatever the
// video's length. Below, a 300 px card and a slide that starts at 110: 190
// px to the end, 110 px to the start.
class TestPreviewRub : public QObject {
  Q_OBJECT

 private slots:
  // A resting finger trembles: within 8 px nothing moves.
  void aTrembleIsNoRub() {
    owl::media::thumbs::PreviewRub rub;
    startAt(rub, 10'000, 60'000);
    QSignalSpy begun(&rub, &owl::media::thumbs::PreviewRub::begun);
    rub.move(106);
    rub.move(94);
    QCOMPARE(begun.count(), 0);
    QVERIFY(!rub.active());
  }

  // Half the way to the right edge is half of what is left of the video;
  // half the way to the left edge, half of what came before. The video
  // waits paused (begun).
  void theEdgesAreTheEnds() {
    owl::media::thumbs::PreviewRub rub;
    startAt(rub, 10'000, 60'000);
    QSignalSpy begun(&rub, &owl::media::thumbs::PreviewRub::begun);
    QSignalSpy seek(&rub, &owl::media::thumbs::PreviewRub::seekRequested);
    rub.move(110);  // Past the tremble: the rub starts here.
    rub.move(205);  // Half of the 190 px: half of the 50 s left.
    QCOMPARE(begun.count(), 1);
    QVERIFY(rub.active());
    QCOMPARE(rub.target(), qint64{35'000});
    QVERIFY(!seek.isEmpty());
    QCOMPARE(seek.first().first().toLongLong(), qint64{10'000});
    rub.move(300);  // The right edge: the end.
    QCOMPARE(rub.target(), qint64{59'950});
    rub.move(55);  // Half of the 110 px: half of the 10 s before.
    QCOMPARE(rub.target(), qint64{5'000});
    rub.move(0);  // The left edge: the start.
    QCOMPARE(rub.target(), qint64{0});
  }

  // The same slide on a ten times longer video goes ten times further: no
  // cap on the span any more (it was 2 min).
  void theSensitivityFollowsTheDuration() {
    owl::media::thumbs::PreviewRub rub;
    startAt(rub, 0, 600'000);
    rub.move(110);
    rub.move(205);
    QCOMPARE(rub.target(), qint64{300'000});
  }

  // Never before the start, nor at the very end.
  void theTargetStaysInTheVideo() {
    owl::media::thumbs::PreviewRub rub;
    startAt(rub, 5'000, 60'000);
    rub.move(90);
    rub.move(-500);
    QCOMPARE(rub.target(), qint64{0});
    rub.move(2'000);
    QCOMPARE(rub.target(), qint64{59'950});
  }

  // Seeks don't pile up: at most one per interval, the newest target last.
  void seeksAreThrottled() {
    owl::media::thumbs::PreviewRub rub;
    startAt(rub, 0, 60'000);
    QSignalSpy seek(&rub, &owl::media::thumbs::PreviewRub::seekRequested);
    rub.move(110);
    for (int x = 111; x <= 160; ++x) rub.move(x);
    QCOMPARE(seek.count(), 1);
    QTRY_COMPARE(seek.count(), 2);
    QCOMPARE(seek.last().first().toLongLong(), rub.target());
  }

  // The finger rests: the exact frame, and the video plays on from there;
  // the next slide starts from that place.
  void aRestPlaysOnFromTheTarget() {
    owl::media::thumbs::PreviewRub rub;
    startAt(rub, 0, 60'000);
    QSignalSpy rested(&rub, &owl::media::thumbs::PreviewRub::rested);
    rub.move(110);
    rub.move(205);  // Half the way to the end: 30 s.
    QTRY_COMPARE(rested.count(), 1);
    QCOMPARE(rested.first().first().toLongLong(), qint64{30'000});
    QVERIFY(!rub.active());
    rub.setPosition(31'000);  // It played on a second.
    QSignalSpy begun(&rub, &owl::media::thumbs::PreviewRub::begun);
    rub.move(210);  // A tremble from where it rested.
    QCOMPARE(begun.count(), 0);
    rub.move(220);  // The next slide starts here: 80 px to the end.
    rub.move(260);  // Half of them: half of the 29 s left.
    QCOMPARE(begun.count(), 1);
    QCOMPARE(rub.target(), qint64{45'500});
  }

  // Lifted mid-rub: the exact target, no rest after.
  void aLiftMidRubKeepsTheTarget() {
    owl::media::thumbs::PreviewRub rub;
    startAt(rub, 0, 60'000);
    QSignalSpy lifted(&rub, &owl::media::thumbs::PreviewRub::lifted);
    QSignalSpy rested(&rub, &owl::media::thumbs::PreviewRub::rested);
    rub.move(110);
    rub.move(205);
    rub.lift();
    QCOMPARE(lifted.count(), 1);
    QCOMPARE(lifted.first().first().toLongLong(), qint64{30'000});
    QVERIFY(!rub.active());
    QTest::qWait(400);
    QCOMPARE(rested.count(), 0);
  }

  // Nothing to move before the video says how long it is.
  void noDurationNoRub() {
    owl::media::thumbs::PreviewRub rub;
    startAt(rub, 0, 0);
    QSignalSpy begun(&rub, &owl::media::thumbs::PreviewRub::begun);
    rub.move(200);
    QCOMPARE(begun.count(), 0);
  }
};

QTEST_GUILESS_MAIN(TestPreviewRub)
#include "tst_previewrub.moc"
