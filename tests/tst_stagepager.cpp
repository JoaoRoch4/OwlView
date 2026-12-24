// SPDX-License-Identifier: BSD-3-Clause
// The player's pages under a finger (StagePager; the user, 2026-12-24: "um
// scroll infinito no modo visualização").

#include <QSignalSpy>
#include <QTest>

#include "stagepager.h"

using owl::media::playback::StagePager;

namespace {

/** A phone's frame, with one to turn to each way. */
void ready(StagePager& pager) {
  pager.setWidth(360);
  pager.setHeight(800);
  pager.setHasNext(true);
  pager.setHasPrevious(true);
  pager.setEnabled(true);
}

}  // namespace

class TestStagePager : public QObject {
  Q_OBJECT

 private slots:
  void upTurnsToTheNext() {
    StagePager pager;
    ready(pager);
    const QSignalSpy turned(&pager, &StagePager::turned);
    QVERIFY(!pager.drag(2, -8));  // Nobody's yet: a tap may be.
    QVERIFY(pager.drag(5, -114));
    QCOMPARE(pager.y(), -100.0);
    QCOMPARE(pager.x(), 0.0);
    QCOMPARE(pager.side(), 1);
    QVERIFY(pager.drag(5, -314));
    pager.release(1500);  // Slow, but far enough.
    QVERIFY(pager.settling());
    QCOMPARE(pager.goal(), -800.0);
    QCOMPARE(turned.count(), 0);  // Once it is out of sight.
    pager.arrive();
    QCOMPARE(turned.count(), 1);
    QCOMPARE(turned.at(0).at(0).toInt(), 1);
    QCOMPARE(pager.position(), 0.0);
    QCOMPARE(pager.side(), 0);
    QVERIFY(!pager.settling());
  }

  void downTurnsBackAndAQuickFlickIsEnough() {
    StagePager pager;
    ready(pager);
    const QSignalSpy turned(&pager, &StagePager::turned);
    QVERIFY(pager.drag(0, 70));
    QCOMPARE(pager.side(), -1);
    pager.release(120);
    QCOMPARE(pager.goal(), 800.0);
    pager.arrive();
    QCOMPARE(turned.at(0).at(0).toInt(), -1);
  }

  // Not far and not quick, or the finger taken away: it falls back.
  void aSmallDragFallsBack() {
    StagePager pager;
    ready(pager);
    const QSignalSpy turned(&pager, &StagePager::turned);
    pager.drag(0, -120);
    pager.release(1500);
    QVERIFY(pager.settling());
    QCOMPARE(pager.goal(), 0.0);
    pager.arrive();
    pager.drag(0, -500);
    pager.cancel();
    QCOMPARE(pager.goal(), 0.0);
    pager.arrive();
    QCOMPARE(turned.count(), 0);
    QCOMPARE(pager.position(), 0.0);
  }

  // Sideways a video is the seek's; a picture goes.
  void sidewaysOnlyAPicture() {
    StagePager pager;
    ready(pager);
    QVERIFY(!pager.drag(-200, 10));
    QCOMPARE(pager.side(), 0);
    pager.setPicture(true);
    QVERIFY(pager.drag(-200, 10));
    QVERIFY(!pager.vertical());
    QCOMPARE(pager.x(), -186.0);
    // Held, it stays on its way, wherever the finger goes.
    QVERIFY(pager.drag(-100, -300));
    QCOMPARE(pager.x(), -86.0);
    QCOMPARE(pager.y(), 0.0);
    pager.release(1500);
    QCOMPARE(pager.goal(), -360.0);
  }

  // At the end it only gives a little.
  void theEndResists() {
    StagePager pager;
    ready(pager);
    pager.setHasNext(false);
    const QSignalSpy turned(&pager, &StagePager::turned);
    QVERIFY(pager.drag(0, -414));
    QCOMPARE(pager.y(), -400 * StagePager::kResist);
    QCOMPARE(pager.side(), 0);
    pager.release(100);
    QCOMPARE(pager.goal(), 0.0);
    pager.arrive();
    QCOMPARE(turned.count(), 0);
    QVERIFY(!pager.turn(1, true));
  }

  // The quick swipe sideways on a video turns by itself.
  void turnsByItself() {
    StagePager pager;
    ready(pager);
    const QSignalSpy turned(&pager, &StagePager::turned);
    QVERIFY(pager.turn(-1, false));
    QCOMPARE(pager.goal(), 360.0);
    QVERIFY(!pager.turn(1, false));  // One at a time.
    pager.arrive();
    QCOMPARE(turned.at(0).at(0).toInt(), -1);
  }

  void offTakesNoFinger() {
    StagePager pager;
    ready(pager);
    pager.drag(0, -300);
    pager.setEnabled(false);  // As a pinch begins.
    QCOMPARE(pager.position(), 0.0);
    QVERIFY(!pager.drag(0, -300));
    QVERIFY(!pager.turn(1, true));
  }
};

QTEST_GUILESS_MAIN(TestStagePager)
#include "tst_stagepager.moc"
