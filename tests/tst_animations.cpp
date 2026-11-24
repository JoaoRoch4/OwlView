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
    WindowSlideAnim anim;
    QCOMPARE(anim.duration(), 250);
    QCOMPARE(anim.exitDuration(), 250);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::OutCubic);
    QCOMPARE(anim.exitCurve().type(), QEasingCurve::InCubic);
  }

  // A list's header hides 1 s after the finger and comes back in 220 ms,
  // the same curves as a window.
  void aBarSlides() {
    BarAnim anim;
    QCOMPARE(anim.duration(), 220);
    QCOMPARE(anim.exitDuration(), 220);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::OutCubic);
    QCOMPARE(anim.exitCurve().type(), QEasingCurve::InCubic);
    QCOMPARE(anim.waitDuration(), 1000);
  }

  // The Home's rail moves like a bar, folds after 2 s and hides 5 s later.
  void theRailFoldsThenHides() {
    RailAnim anim;
    QCOMPARE(anim.duration(), 220);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::OutCubic);
    QCOMPARE(anim.waitDuration(), 2000);
    QCOMPARE(anim.foldedDuration(), 5000);
  }

  // The player's controls over the video fade in a second both ways; the
  // seek bar settles back in half that.
  void theControlsFade() {
    ControlsAnim anim;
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
    IconAnim anim;
    QCOMPARE(anim.duration(), 150);
    QCOMPARE(anim.turn(), 180.0);
    QCOMPARE(anim.exitDuration(), 150);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::Linear);
    QCOMPARE(anim.exitCurve().type(), QEasingCurve::Linear);
  }

  // Something appearing in place (the metadata's "Copied"): 200 ms, even,
  // and gone 1.5 s later.
  void aFade() {
    FadeAnim anim;
    QCOMPARE(anim.duration(), 200);
    QCOMPARE(anim.waitDuration(), 1500);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::Linear);
  }

  // A spinner's whole turn, over and over: 900 ms, even.
  void aSpin() {
    SpinAnim anim;
    QCOMPARE(anim.duration(), 900);
    QCOMPARE(anim.turn(), 360.0);
    QCOMPARE(anim.loops(), -1);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::Linear);
  }

  // Back to the top of a list: 350 ms, easing out.
  void aScroll() {
    ScrollAnim anim;
    QCOMPARE(anim.duration(), 350);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::OutCubic);
  }

  // The open tab's mark and ink come over in 160 ms, easing out.
  void aTabChanges() {
    TabAnim anim;
    QCOMPARE(anim.duration(), 160);
    QCOMPARE(anim.exitDuration(), 160);
    QCOMPARE(anim.enterCurve().type(), QEasingCurve::OutCubic);
    // Nothing of its own: it neither waits, turns nor repeats.
    QCOMPARE(anim.waitDuration(), 0);
    QCOMPARE(anim.turn(), 0.0);
    QCOMPARE(anim.loops(), 1);
  }

  // One call for both ways, for the bindings that know which way they go.
  void eachWayByOneCall() {
    WindowSlideAnim anim;
    QCOMPARE(anim.durationFor(true), anim.duration());
    QCOMPARE(anim.durationFor(false), anim.exitDuration());
    QCOMPARE(anim.curveFor(true).type(), QEasingCurve::OutCubic);
    QCOMPARE(anim.curveFor(false).type(), QEasingCurve::InCubic);
  }

  // Every value QML reads is a FINAL property of the base.
  void qmlReadsTheBase() {
    const QMetaObject& meta = Animations::staticMetaObject;
    for (const char* name : {"duration", "exitDuration", "enterCurve",
                             "exitCurve", "waitDuration", "turn", "loops"}) {
      const int index = meta.indexOfProperty(name);
      QVERIFY2(index >= 0, name);
      QVERIFY2(meta.property(index).isFinal(), name);
    }
    QVERIFY(ControlsAnim::staticMetaObject.indexOfProperty("settleDuration") >=
            0);
    QVERIFY(RailAnim::staticMetaObject.indexOfProperty("foldedDuration") >= 0);
  }
};

QTEST_GUILESS_MAIN(TestAnimations)
#include "tst_animations.moc"
