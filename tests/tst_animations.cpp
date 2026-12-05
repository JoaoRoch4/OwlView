// SPDX-License-Identifier: BSD-3-Clause

#include <QEasingCurve>
#include <QMetaObject>
#include <QMetaProperty>
#include <QTest>

#include "animations.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

// Every movement's timing in one tree of classes (the user's request of
// 2026-11-24: "cria a classe animations", with "subs com tabAnin iconAnin
// windowSlideAnin etc"): how long each kind takes and along which curve,
// coming in and going away. QML only reads them.
class TestAnimations : public QObject {
  Q_OBJECT

 private slots:
  // A drawer slides in easing out and away easing in, in 250 ms each way:
  // the times the two drawers had in QML before this tree.
  void aWindowSlides() {
    owl::presentation::style::WindowSlideAnim anim;
    QCOMPARE(anim.duration(), 250);
    QCOMPARE(anim.exitDuration(), 250);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::OutCubic);
    QCOMPARE(anim.exitCurve().type(), QEasingCurve::InCubic);
  }

  // A list's header hides 1 s after the finger and comes back in 220 ms,
  // the same curves as a window.
  void aBarSlides() {
    owl::presentation::style::BarAnim anim;
    QCOMPARE(anim.duration(), 220);
    QCOMPARE(anim.exitDuration(), 220);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::OutCubic);
    QCOMPARE(anim.exitCurve().type(), QEasingCurve::InCubic);
    QCOMPARE(anim.waitDuration(), 1000);
  }

  // The Home's rail moves like a bar, folds after 2 s and hides 5 s later.
  void theRailFoldsThenHides() {
    owl::presentation::style::RailAnim anim;
    QCOMPARE(anim.duration(), 220);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::OutCubic);
    QCOMPARE(anim.waitDuration(), 2000);
    QCOMPARE(anim.foldedDuration(), 5000);
  }

  // The player's controls over the video fade in a second both ways; the
  // seek bar settles back in half that.
  void theControlsFade() {
    owl::presentation::style::ControlsAnim anim;
    QCOMPARE(anim.duration(), 1000);
    QCOMPARE(anim.exitDuration(), 1000);
    QCOMPARE(anim.settleDuration(), 500);
    QCOMPARE(anim.waitDuration(), 3000);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::InOutQuad);
    QCOMPARE(anim.exitCurve().type(), QEasingCurve::InOutQuad);
  }

  // A control changing state (a switch's knob, a chevron turning): 150 ms,
  // even.
  void anIconTurns() {
    owl::presentation::style::IconAnim anim;
    QCOMPARE(anim.duration(), 150);
    QCOMPARE(anim.turn(), 180.0);
    QCOMPARE(anim.exitDuration(), 150);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::Linear);
    QCOMPARE(anim.exitCurve().type(), QEasingCurve::Linear);
  }

  // Something appearing in place (the metadata's "Copied"): 200 ms, even,
  // and gone 1.5 s later.
  void aFade() {
    owl::presentation::style::FadeAnim anim;
    QCOMPARE(anim.duration(), 200);
    QCOMPARE(anim.waitDuration(), 1500);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::Linear);
  }

  // A spinner's whole turn, over and over: 900 ms, even.
  void aSpin() {
    owl::presentation::style::SpinAnim anim;
    QCOMPARE(anim.duration(), 900);
    QCOMPARE(anim.turn(), 360.0);
    QCOMPARE(anim.loops(), -1);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::Linear);
  }

  // Back to the top of a list: 350 ms, easing out.
  void aScroll() {
    owl::presentation::style::ScrollAnim anim;
    QCOMPARE(anim.duration(), 350);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::OutCubic);
  }

  // The open tab's mark and ink come over in 160 ms, easing out.
  void aTabChanges() {
    owl::presentation::style::TabAnim anim;
    QCOMPARE(anim.duration(), 160);
    QCOMPARE(anim.exitDuration(), 160);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::OutCubic);
    // Nothing of its own: it neither waits, turns nor repeats.
    QCOMPARE(anim.waitDuration(), 0);
    QCOMPARE(anim.turn(), 0.0);
    QCOMPARE(anim.loops(), 1);
  }

  // What goes by itself appears at once and stays its time: the error 5 s,
  // the way back 6 s, back to the start 4 s.
  void noticesWait() {
    owl::presentation::style::ErrorNoticeAnim error;
    QCOMPARE(error.duration(), 0);
    QCOMPARE(error.waitDuration(), 5000);
    owl::presentation::style::ReturnOfferAnim back;
    QCOMPARE(back.duration(), 0);
    QCOMPARE(back.waitDuration(), 6000);
    owl::presentation::style::RestartOfferAnim restart;
    QCOMPARE(restart.duration(), 0);
    QCOMPARE(restart.waitDuration(), 4000);
  }

  // A toast stays 2 s and 25 ms a character, never under 2.6 s nor over
  // 3.2 s: the times Toast.qml had.
  void aToastStaysByItsLength() {
    owl::presentation::style::ToastAnim anim;
    QCOMPARE(anim.duration(), 0);
    QCOMPARE(anim.waitDuration(), 2600);
    QCOMPARE(anim.longestWait(), 3200);
    QCOMPARE(anim.waitFor(0), 2600);
    QCOMPARE(anim.waitFor(10), 2600);  // "Added to X": a few words.
    QCOMPARE(anim.waitFor(30), 2750);
    QCOMPARE(anim.waitFor(48), 3200);
    QCOMPARE(anim.waitFor(200), 3200);  // A long line.
  }

  // The video's gestures, the Image Board Helper's times: 2× after 400 ms,
  // a second tap within 300, a tap under 250, a scrub after 250, a swipe
  // under 600, the badge for 700.
  void theGesturesTimes() {
    owl::presentation::style::GestureAnim anim;
    QCOMPARE(anim.holdDuration(), 400);
    QCOMPARE(anim.doubleTapWindow(), 300);
    QCOMPARE(anim.tapDuration(), 250);
    QCOMPARE(anim.scrubDelay(), 250);
    QCOMPARE(anim.swipeDuration(), 600);
    QCOMPARE(anim.waitDuration(), 700);
    QCOMPARE(anim.duration(), 0);
  }

  // A still finger on a thumbnail starts its preview after 200 ms, the
  // Image Board Helper's HOLD_MS.
  void aThumbnailsHold() {
    owl::presentation::style::RubAnim anim;
    QCOMPARE(anim.holdDuration(), 200);
    QCOMPARE(anim.duration(), 0);
  }

  // Quick events gathered into one: the search once typing pauses 150 ms,
  // a drag's seeks at most every 150 ms, a loading thumbnail's look every
  // 200 ms. Nothing moves.
  void pacesGather() {
    owl::presentation::style::SearchPaceAnim search;
    QCOMPARE(search.waitDuration(), 150);
    QCOMPARE(search.duration(), 0);
    owl::presentation::style::ScrubPaceAnim scrub;
    QCOMPARE(scrub.waitDuration(), 150);
    QCOMPARE(scrub.duration(), 0);
    owl::presentation::style::ThumbCheckPaceAnim check;
    QCOMPARE(check.waitDuration(), 200);
    QCOMPARE(check.duration(), 0);
  }

  // One call for both ways, for the bindings that know which way they go.
  void eachWayByOneCall() {
    owl::presentation::style::WindowSlideAnim anim;
    QCOMPARE(anim.durationFor(true), anim.duration());
    QCOMPARE(anim.durationFor(false), anim.exitDuration());
    QCOMPARE(anim.curveFor(true).type(), QEasingCurve::OutCubic);
    QCOMPARE(anim.curveFor(false).type(), QEasingCurve::InCubic);
  }

  // Every value QML reads is a FINAL property of the base.
  void qmlReadsTheBase() {
    const QMetaObject& meta =
        owl::presentation::style::Animations::staticMetaObject;
    for (const char* name : {"duration", "exitDuration", "enterCurve",
                             "exitCurve", "waitDuration", "turn", "loops"}) {
      const int index = meta.indexOfProperty(name);
      QVERIFY2(index >= 0, name);
      QVERIFY2(meta.property(index).isFinal(), name);
    }
    QVERIFY(owl::presentation::style::ControlsAnim::staticMetaObject
                .indexOfProperty("settleDuration") >= 0);
    QVERIFY(
        owl::presentation::style::RailAnim::staticMetaObject.indexOfProperty(
            "foldedDuration") >= 0);
    QVERIFY(
        owl::presentation::style::ToastAnim::staticMetaObject.indexOfProperty(
            "longestWait") >= 0);
    QVERIFY(owl::presentation::style::ToastAnim::staticMetaObject.indexOfMethod(
                "waitFor(int)") >= 0);
    for (const char* name : {"holdDuration", "doubleTapWindow", "tapDuration",
                             "scrubDelay", "swipeDuration"}) {
      QVERIFY2(owl::presentation::style::GestureAnim::staticMetaObject
                       .indexOfProperty(name) >= 0,
               name);
    }
  }
};

QTEST_GUILESS_MAIN(TestAnimations)
#include "tst_animations.moc"
