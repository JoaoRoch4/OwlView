// SPDX-License-Identifier: BSD-3-Clause

#ifndef ANIMATIONS_H
#define ANIMATIONS_H

#include <qqmlregistration.h>

#include <QEasingCurve>
#include <QObject>

// The root of how the app moves (the user's request of 2026-11-24: "cria a
// classe animations", with "subs com tabAnin iconAnin windowSlideAnin etc"):
// every number of every movement, as virtual values each kind overrides,
// like Draw's tree for how things look: how long it takes and along which
// curve, coming in and going away, how long it waits before going on its
// own, how far it turns. QML only plays them (duration: anim.duration,
// easing: anim.enterCurve, durationFor/curveFor when a binding knows which
// way it goes) and types no number of its own ("quando você digita um valor
// fixo no qml fica super difícil achar depois"), so every drawer slides
// alike and every tab changes alike, and each value is found here.
//
// Animations                (abstract: the times and curves, even by default)
// ├── SlideAnim             (abstract: in easing out, away easing in)
// │   ├── WindowSlideAnim   250 ms  the drawers
// │   └── BarAnim           220 ms  the bars that hide (a list's header),
// │       │                         1 s after the finger
// │       └── RailAnim              the Home's rail: folds after 2 s,
// │                                 hides 5 s later
// ├── ControlsAnim          1 s     the player's controls over the video,
// │                                 3 s after the last touch
// ├── IconAnim              150 ms  a control changing state (a 180° turn)
// ├── FadeAnim              200 ms  something appearing in place, 1.5 s
// ├── SpinAnim              900 ms  a spinner's turn (360°, forever)
// ├── ScrollAnim            350 ms  back to the top of a list
// └── TabAnim               160 ms  the open tab's mark and ink
//
// The values are constants: a movement's timing never changes while the app
// runs. Plain virtual classes, not templates: moc can't read a QObject
// template, and QML can only name a type moc has read.
class Animations : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Animations is abstract: use one of its kinds (TabAnim…)")
  // Coming in (opening, showing), in ms.
  Q_PROPERTY(int duration READ duration CONSTANT FINAL)
  // Going away (closing, hiding), in ms.
  Q_PROPERTY(int exitDuration READ exitDuration CONSTANT FINAL)
  // The curve coming in, and going away.
  Q_PROPERTY(QEasingCurve enterCurve READ enterCurve CONSTANT FINAL)
  Q_PROPERTY(QEasingCurve exitCurve READ exitCurve CONSTANT FINAL)
  // How long it stays before going on its own, in ms (0: it never does).
  Q_PROPERTY(int waitDuration READ waitDuration CONSTANT FINAL)
  // How far it turns, in degrees (0: it doesn't).
  Q_PROPERTY(qreal turn READ turn CONSTANT FINAL)
  // How many times it plays (-1, Animation.Infinite: until stopped).
  Q_PROPERTY(int loops READ loops CONSTANT FINAL)

 public:
  using QObject::QObject;
  ~Animations() override;

  virtual int duration() const = 0;
  // The same both ways unless a kind says otherwise.
  virtual int exitDuration() const { return duration(); }
  // Even, unless a kind eases.
  virtual QEasingCurve enterCurve() const { return QEasingCurve::Linear; }
  virtual QEasingCurve exitCurve() const { return enterCurve(); }
  virtual int waitDuration() const { return 0; }
  virtual qreal turn() const { return 0; }
  virtual int loops() const { return 1; }

  // Coming in (true) or going away (false), for a binding that knows.
  Q_INVOKABLE int durationFor(bool entering) const;
  Q_INVOKABLE QEasingCurve curveFor(bool entering) const;
};

// What comes in from an edge and goes back to it: it slows as it arrives
// and speeds up as it leaves.
class SlideAnim : public Animations {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("SlideAnim is abstract: use WindowSlideAnim or BarAnim")

 public:
  using Animations::Animations;
  ~SlideAnim() override;

  QEasingCurve enterCurve() const override { return QEasingCurve::OutCubic; }
  QEasingCurve exitCurve() const override { return QEasingCurve::InCubic; }
};

// A drawer (the playlist's, the files') sliding in and out.
class WindowSlideAnim : public SlideAnim {
  Q_OBJECT
  QML_ELEMENT

 public:
  using SlideAnim::SlideAnim;
  ~WindowSlideAnim() override;

  int duration() const override { return 250; }
};

// A bar that hides and comes back: the header over a list (IdleHide), a
// second after the finger leaves it.
class BarAnim : public SlideAnim {
  Q_OBJECT
  QML_ELEMENT

 public:
  using SlideAnim::SlideAnim;
  ~BarAnim() override;

  int duration() const override { return 220; }
  int waitDuration() const override { return 1000; }
};

// The Home's rail: open, it folds to the mini rail 2 s after the finger
// (waitDuration; the user's request, 2026-11-22), and the mini rail hides
// 5 s later (foldedDuration).
class RailAnim : public BarAnim {
  Q_OBJECT
  QML_ELEMENT
  // How long the mini rail stays before it hides, in ms.
  Q_PROPERTY(int foldedDuration READ foldedDuration CONSTANT FINAL)

 public:
  using BarAnim::BarAnim;
  ~RailAnim() override;

  int waitDuration() const override { return 2000; }
  virtual int foldedDuration() const { return 5000; }
};

// The player's controls over the video (the bars, the seek bar) fading and
// sliding away 3 s after the last touch and back, slowly enough not to
// startle. One for both modules: Config holds it and forwards its values
// as plain ints and easing curves, since MediaControls can't name the app's
// types.
class ControlsAnim : public Animations {
  Q_OBJECT
  QML_ELEMENT
  // The seek bar settling back into place when the controls come back, in
  // ms: quicker than its fade.
  Q_PROPERTY(int settleDuration READ settleDuration CONSTANT FINAL)

 public:
  using Animations::Animations;
  ~ControlsAnim() override;

  int duration() const override { return 1000; }
  QEasingCurve enterCurve() const override { return QEasingCurve::InOutQuad; }
  int waitDuration() const override { return 3000; }
  virtual int settleDuration() const { return 500; }
};

// A control changing state: a switch's knob crossing, a chevron turning
// over (turn).
class IconAnim : public Animations {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Animations::Animations;
  ~IconAnim() override;

  int duration() const override { return 150; }
  qreal turn() const override { return 180; }
};

// Something appearing in place and going after a while (the metadata's
// "Copied").
class FadeAnim : public Animations {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Animations::Animations;
  ~FadeAnim() override;

  int duration() const override { return 200; }
  int waitDuration() const override { return 1500; }
};

// One turn of a spinner, repeated while it waits (a folder loading).
class SpinAnim : public Animations {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Animations::Animations;
  ~SpinAnim() override;

  int duration() const override { return 900; }
  qreal turn() const override { return 360; }
  int loops() const override { return -1; }
};

// A list going back to its top (a tap on the open tab, ScrollTop).
class ScrollAnim : public Animations {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Animations::Animations;
  ~ScrollAnim() override;

  int duration() const override { return 350; }
  QEasingCurve enterCurve() const override { return QEasingCurve::OutCubic; }
};

// The open tab changing in a text tab bar (TextTabs, PlaylistTabs): the
// mark under it and its ink come over, the old one's go.
class TabAnim : public Animations {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Animations::Animations;
  ~TabAnim() override;

  int duration() const override { return 160; }
  QEasingCurve enterCurve() const override { return QEasingCurve::OutCubic; }
};

#endif  // ANIMATIONS_H
