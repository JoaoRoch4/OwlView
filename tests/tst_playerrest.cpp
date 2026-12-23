// SPDX-License-Identifier: BSD-3-Clause

#include <QSignalSpy>
#include <QTest>

#include "playerrest.h"

// When the player lets go of its media and when it loads it back (the
// user, 2026-12-14: "faz o player liberar a memória quando o video perder
// o foco ou for pro background"): at once in the background while paused,
// a moment after the Home covers it, never while it plays, and back
// paused at its place once it is on screen again.
namespace {

using owl::media::playback::PlayerRest;

/** A rest with something loaded, paused, on screen, and a short delay. */
struct Rest {
  PlayerRest rest;
  QSignalSpy rested{&rest, &PlayerRest::restNow};
  QSignalSpy woken{&rest, &PlayerRest::wakeNow};

  Rest() {
    rest.setCoveredDelay(50);
    rest.setHolding(true);
    rest.setPlaying(false);
    rest.setShown(true);
    rest.setForeground(true);
  }
};

}  // namespace

class TestPlayerRest : public QObject {
  Q_OBJECT

 private slots:
  void pausedInTheBackgroundRestsAtOnce() {
    Rest r;
    r.rest.setForeground(false);
    QCOMPARE(r.rested.count(), 1);
    QVERIFY(r.rest.rested());
  }

  // Gone to the background playing (the user, 2026-12-14: "Isso nao pode em
  // audios ou se o app for pra background tocando"): kept for the whole
  // stay there, even paused from the notification, which plays it again.
  void goneToTheBackgroundPlayingItKeepsItsMedia() {
    Rest r;
    r.rest.setPlaying(true);
    r.rest.setForeground(false);
    r.rest.setPlaying(false);     // The notification's pause.
    r.rest.setForeground(false);  // Hidden, then Suspended: the same stay.
    QTest::qWait(150);
    QCOMPARE(r.rested.count(), 0);
    // Back, then away again paused: a new stay, so it rests.
    r.rest.setForeground(true);
    r.rest.setForeground(false);
    QCOMPARE(r.rested.count(), 1);
  }

  // Played from the notification while away (it had rested): kept too.
  void playedWhileAwayItKeepsItsMedia() {
    Rest r;
    r.rest.setShown(false);
    r.rest.setPlaying(true);
    r.rest.setForeground(false);
    r.rest.setPlaying(false);
    QTest::qWait(150);
    QCOMPARE(r.rested.count(), 0);
  }

  void coveredItRestsAMomentLater() {
    Rest r;
    r.rest.setShown(false);
    QCOMPARE(r.rested.count(), 0);
    QTRY_COMPARE(r.rested.count(), 1);
  }

  // The Home looked at and left at once: nothing let go of, nothing to
  // load again.
  void coveredAndBackAtOnceKeepsIt() {
    Rest r;
    r.rest.setShown(false);
    r.rest.setShown(true);
    QTest::qWait(150);
    QCOMPARE(r.rested.count(), 0);
  }

  void playingStartedWhileCoveredKeepsIt() {
    Rest r;
    r.rest.setShown(false);
    r.rest.setPlaying(true);
    QTest::qWait(150);
    QCOMPARE(r.rested.count(), 0);
  }

  void backOnScreenItWakes() {
    Rest r;
    r.rest.setForeground(false);
    r.rest.setHolding(false);  // What the rest itself let go of.
    QCOMPARE(r.woken.count(), 0);
    r.rest.setForeground(true);
    QCOMPARE(r.woken.count(), 1);
    QVERIFY(!r.rest.rested());
  }

  // Back in the foreground but still under the Home: it stays at rest
  // until the player shows.
  void inTheForegroundButCoveredItWaits() {
    Rest r;
    r.rest.setShown(false);
    r.rest.setForeground(false);
    QCOMPARE(r.rested.count(), 1);
    r.rest.setForeground(true);
    QCOMPARE(r.woken.count(), 0);
    r.rest.setShown(true);
    QCOMPARE(r.woken.count(), 1);
  }

  void nothingHeldNothingToLetGo() {
    Rest r;
    r.rest.setHolding(false);
    r.rest.setForeground(false);
    QCOMPARE(r.rested.count(), 0);
  }

  void itRestsOnce() {
    Rest r;
    r.rest.setShown(false);
    r.rest.setForeground(false);
    r.rest.setForeground(true);
    r.rest.setForeground(false);
    QTest::qWait(150);
    QCOMPARE(r.rested.count(), 1);
  }

  // The notification's play while at rest: woken to play, by the session.
  void wokenByHandItRestsNoMore() {
    Rest r;
    r.rest.setForeground(false);
    r.rest.woke(true);
    QVERIFY(!r.rest.rested());
    QCOMPARE(r.woken.count(), 0);  // The session loads it itself.
  }

  // The notification stays while at rest (the user, 2026-12-23), so its play
  // comes in the background: the video is there before it plays (it loads,
  // then goes to its place), and must not be let go of in between.
  void wokenToPlayInTheBackgroundItKeepsWhatItLoads() {
    Rest r;
    r.rest.setForeground(false);
    QCOMPARE(r.rested.count(), 1);
    r.rest.setHolding(false);  // Let go of.
    r.rest.woke(true);
    r.rest.setHolding(true);  // Loaded, not playing yet.
    QCOMPARE(r.rested.count(), 1);
    r.rest.setPlaying(true);
    r.rest.setPlaying(false);  // Paused from the notification.
    QCOMPARE(r.rested.count(), 1);
    // Back, and gone again paused: another stay, and it rests.
    r.rest.setForeground(true);
    r.rest.setForeground(false);
    QCOMPARE(r.rested.count(), 2);
  }

  // Loaded in the background only to be there, it rests again.
  void loadedPausedInTheBackgroundItRestsAgain() {
    Rest r;
    r.rest.setForeground(false);
    r.rest.setHolding(false);
    r.rest.woke(false);
    r.rest.setHolding(true);
    QCOMPARE(r.rested.count(), 2);
  }
};

QTEST_GUILESS_MAIN(TestPlayerRest)
#include "tst_playerrest.moc"
