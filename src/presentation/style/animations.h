// SPDX-License-Identifier: BSD-3-Clause

#ifndef ANIMATIONS_H
#define ANIMATIONS_H

#include <qqmlregistration.h>

#include <QEasingCurve>
#include <QObject>

namespace owl::presentation::style {

/**
 * The root of how the app moves (the user's request of 2026-11-24: "cria a
 * classe animations", with "subs com tabAnin iconAnin windowSlideAnin etc"):
 * every number of every movement and every wait, as virtual values each
 * kind overrides, like Draw's tree for how things look: how long it takes
 * and along which curve, coming in and going away, how long it waits before
 * going on its own, how far it turns. QML only plays them (duration:
 * anim.duration, easing: anim.enterCurve, durationFor/curveFor when a
 * binding knows which way it goes) and types no number of its own ("quando
 * você digita um valor fixo no qml fica super difícil achar depois"), so
 * every drawer slides alike and every tab changes alike, and each value is
 * found here.
 *
 * Animations                (abstract: the times and curves, even by default)
 * ├── SlideAnim             (abstract: in easing out, away easing in)
 * │   ├── WindowSlideAnim   250 ms  the drawers
 * │   └── BarAnim           220 ms  the bars that hide (a list's header),
 * │       │                         1 s after the finger
 * │       └── RailAnim              the Home's rail: folds after 2 s,
 * │                                 hides 5 s later
 * ├── ControlsAnim          1 s     the player's controls over the video,
 * │                                 3 s after the last touch
 * ├── IconAnim              150 ms  a control changing state (a 180° turn)
 * ├── FadeAnim              200 ms  something appearing in place, 1.5 s
 * ├── SpinAnim              900 ms  a spinner's turn (360°, forever)
 * ├── ScrollAnim            350 ms  back to the top of a list
 * ├── TabAnim               160 ms  the open tab's mark and ink
 * ├── NoticeAnim            (abstract: shown at once, gone by itself)
 * │   ├── ErrorNoticeAnim   5 s     the player's error
 * │   ├── ToastAnim         2.6–3.2 s by the text's length
 * │   ├── ReturnOfferAnim   6 s     the way back after a thumbnail's scrub
 * │   └── RestartOfferAnim  4 s     back to the start of a resumed entry
 * ├── GestureAnim                   the video's gestures: hold 400 ms, a
 * │                                 second tap within 300, a tap under 250,
 * │                                 a scrub after 250, a swipe under 600,
 * │                                 the badge for 700
 * ├── RubAnim               200 ms  the hold on a thumbnail that plays it
 * └── PaceAnim              (abstract: quick events gathered into one)
 *     ├── SearchPaceAnim    150 ms  the Home's search, once typing pauses
 *     ├── ScrubPaceAnim     150 ms  a drag-to-seek's seeks, one at most
 *     └── ThumbCheckPaceAnim 200 ms a loading thumbnail's look at the screen
 *
 * The values are constants: a movement's timing never changes while the app
 * runs. Plain virtual classes, not templates: moc can't read a QObject
 * template, and QML can only name a type moc has read.
 */
class Animations : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Animations is abstract: use one of its kinds (TabAnim…)")
  /** Coming in (opening, showing), in ms. */
  Q_PROPERTY(int duration READ duration CONSTANT FINAL)
  /** Going away (closing, hiding), in ms. */
  Q_PROPERTY(int exitDuration READ exitDuration CONSTANT FINAL)
  /** The curve coming in, and going away. */
  Q_PROPERTY(QEasingCurve enterCurve READ enterCurve CONSTANT FINAL)
  Q_PROPERTY(QEasingCurve exitCurve READ exitCurve CONSTANT FINAL)
  /** How long it stays before going on its own, in ms (0: it never does). */
  Q_PROPERTY(int waitDuration READ waitDuration CONSTANT FINAL)
  /** How far it turns, in degrees (0: it doesn't). */
  Q_PROPERTY(qreal turn READ turn CONSTANT FINAL)
  /** How many times it plays (-1, Animation.Infinite: until stopped). */
  Q_PROPERTY(int loops READ loops CONSTANT FINAL)

 public:
  using QObject::QObject;
  ~Animations() override;

  virtual int duration() const = 0;
  /** The same both ways unless a kind says otherwise. */
  virtual int exitDuration() const { return duration(); }
  /** Even, unless a kind eases. */
  virtual QEasingCurve enterCurve() const { return QEasingCurve::Linear; }
  virtual QEasingCurve exitCurve() const { return enterCurve(); }
  virtual int waitDuration() const { return 0; }
  virtual qreal turn() const { return 0; }
  virtual int loops() const { return 1; }

  /** Coming in (true) or going away (false), for a binding that knows. */
  Q_INVOKABLE int durationFor(bool entering) const;
  Q_INVOKABLE QEasingCurve curveFor(bool entering) const;
};

/**
 * What comes in from an edge and goes back to it: it slows as it arrives
 * and speeds up as it leaves.
 */
class SlideAnim : public owl::presentation::style::Animations {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("SlideAnim is abstract: use WindowSlideAnim or BarAnim")

 public:
  using Animations::Animations;
  ~SlideAnim() override;

  QEasingCurve enterCurve() const override { return QEasingCurve::OutCubic; }
  QEasingCurve exitCurve() const override { return QEasingCurve::InCubic; }
};

/** A drawer (the playlist's, the files') sliding in and out. */
class WindowSlideAnim : public owl::presentation::style::SlideAnim {
  Q_OBJECT
  QML_ELEMENT

 public:
  using SlideAnim::SlideAnim;
  ~WindowSlideAnim() override;

  int duration() const override { return 250; }
};

/**
 * A page of the player let go (StagePages): the picture or the video on show
 * leaves and the next comes in behind it, or it falls back. Quick: a finger
 * goes through many.
 */
class PageAnim : public owl::presentation::style::SlideAnim {
  Q_OBJECT
  QML_ELEMENT

 public:
  using SlideAnim::SlideAnim;
  ~PageAnim() override;

  int duration() const override { return 200; }
};

/**
 * A bar that hides and comes back: the header over a list (IdleHide), a
 * second after the finger leaves it.
 */
class BarAnim : public owl::presentation::style::SlideAnim {
  Q_OBJECT
  QML_ELEMENT

 public:
  using SlideAnim::SlideAnim;
  ~BarAnim() override;

  int duration() const override { return 220; }
  int waitDuration() const override { return 1000; }
};

/**
 * The Home's rail: open, it folds to the mini rail 2 s after the finger
 * (waitDuration; the user's request, 2026-11-22), and the mini rail hides
 * 5 s later (foldedDuration).
 */
class RailAnim : public owl::presentation::style::BarAnim {
  Q_OBJECT
  QML_ELEMENT
  /** How long the mini rail stays before it hides, in ms. */
  Q_PROPERTY(int foldedDuration READ foldedDuration CONSTANT FINAL)

 public:
  using BarAnim::BarAnim;
  ~RailAnim() override;

  int waitDuration() const override { return 2000; }
  virtual int foldedDuration() const { return 5000; }
};

/**
 * The player's controls over the video (the bars, the seek bar) fading and
 * sliding away 3 s after the last touch and back, slowly enough not to
 * startle. One for both modules: Config holds it and forwards its values
 * as plain ints and easing curves, since MediaControls can't name the app's
 * types.
 */
class ControlsAnim : public owl::presentation::style::Animations {
  Q_OBJECT
  QML_ELEMENT
  /**
   * The seek bar settling back into place when the controls come back, in
   * ms: quicker than its fade.
   */
  Q_PROPERTY(int settleDuration READ settleDuration CONSTANT FINAL)

 public:
  using Animations::Animations;
  ~ControlsAnim() override;

  int duration() const override { return 1000; }
  QEasingCurve enterCurve() const override { return QEasingCurve::InOutQuad; }
  int waitDuration() const override { return 3000; }
  virtual int settleDuration() const { return 500; }
};

/**
 * A control changing state: a switch's knob crossing, a chevron turning
 * over (turn).
 */
class IconAnim : public owl::presentation::style::Animations {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Animations::Animations;
  ~IconAnim() override;

  int duration() const override { return 150; }
  qreal turn() const override { return 180; }
};

/**
 * Something appearing in place and going after a while (the metadata's
 * "Copied").
 */
class FadeAnim : public owl::presentation::style::Animations {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Animations::Animations;
  ~FadeAnim() override;

  int duration() const override { return 200; }
  int waitDuration() const override { return 1500; }
};

/** One turn of a spinner, repeated while it waits (a folder loading). */
class SpinAnim : public owl::presentation::style::Animations {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Animations::Animations;
  ~SpinAnim() override;

  int duration() const override { return 900; }
  qreal turn() const override { return 360; }
  int loops() const override { return -1; }
};

/** A list going back to its top (a tap on the open tab, ScrollTop). */
class ScrollAnim : public owl::presentation::style::Animations {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Animations::Animations;
  ~ScrollAnim() override;

  int duration() const override { return 350; }
  QEasingCurve enterCurve() const override { return QEasingCurve::OutCubic; }
};

/**
 * The open tab changing in a text tab bar (TextTabs, PlaylistTabs): the
 * mark under it and its ink come over, the old one's go.
 */
class TabAnim : public owl::presentation::style::Animations {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Animations::Animations;
  ~TabAnim() override;

  int duration() const override { return 160; }
  QEasingCurve enterCurve() const override { return QEasingCurve::OutCubic; }
};

/**
 * Something shown over the screen that goes by itself (waitDuration): it
 * appears at once, nothing slides.
 */
class NoticeAnim : public owl::presentation::style::Animations {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("NoticeAnim is abstract: use one of its kinds (ToastAnim…)")

 public:
  using Animations::Animations;
  ~NoticeAnim() override;

  int duration() const override { return 0; }
};

/** The player's error (ErrorPopup): long enough to read FFmpeg's messages. */
class ErrorNoticeAnim : public owl::presentation::style::NoticeAnim {
  Q_OBJECT
  QML_ELEMENT

 public:
  using NoticeAnim::NoticeAnim;
  ~ErrorNoticeAnim() override;

  int waitDuration() const override { return 5000; }
};

/**
 * A short message at the bottom of a panel (Toast): about 2.6 s for a few
 * words, up to 3.2 s for a long line (waitFor).
 */
class ToastAnim : public owl::presentation::style::NoticeAnim {
  Q_OBJECT
  QML_ELEMENT
  /** The longest it stays, whatever the text, in ms. */
  Q_PROPERTY(int longestWait READ longestWait CONSTANT FINAL)

 public:
  using NoticeAnim::NoticeAnim;
  ~ToastAnim() override;

  /** The shortest: a few words. */
  int waitDuration() const override { return 2600; }
  virtual int longestWait() const { return 3200; }

  /**
   * How long a text of this many characters stays: 2 s and 25 ms a
   * character, between waitDuration and longestWait.
   */
  Q_INVOKABLE int waitFor(int length) const;
};

/**
 * The way back to where a video was, after a scrub on its thumbnail started
 * it elsewhere (ReturnButton).
 */
class ReturnOfferAnim : public owl::presentation::style::NoticeAnim {
  Q_OBJECT
  QML_ELEMENT

 public:
  using NoticeAnim::NoticeAnim;
  ~ReturnOfferAnim() override;

  int waitDuration() const override { return 6000; }
};

/**
 * Back to the start, when an entry resumed where it was left (RestartButton).
 */
class RestartOfferAnim : public owl::presentation::style::NoticeAnim {
  Q_OBJECT
  QML_ELEMENT

 public:
  using NoticeAnim::NoticeAnim;
  ~RestartOfferAnim() override;

  int waitDuration() const override { return 4000; }
};

/**
 * The video's gestures (VideoGestures, the Image Board Helper's
 * installVideoGestures: the same times as the script): how long a finger
 * stays or moves for each to count, and the badge's ("2×", "+5s") moment
 * (waitDuration). The hold that opens a paused video's menu is the user's
 * setting (Preferences::holdSeconds), not here.
 */
class GestureAnim : public owl::presentation::style::Animations {
  Q_OBJECT
  QML_ELEMENT
  /** A still finger on a playing video plays at 2× after this, in ms. */
  Q_PROPERTY(int holdDuration READ holdDuration CONSTANT FINAL)
  /** A first tap waits this long for a second one, in ms. */
  Q_PROPERTY(int doubleTapWindow READ doubleTapWindow CONSTANT FINAL)
  /** A press longer than this is no tap, in ms. */
  Q_PROPERTY(int tapDuration READ tapDuration CONSTANT FINAL)
  /**
   * A drag sideways seeks only after this, so a quick swipe still moves to
   * the next file, in ms.
   */
  Q_PROPERTY(int scrubDelay READ scrubDelay CONSTANT FINAL)
  /** A swipe is quicker than this, in ms. */
  Q_PROPERTY(int swipeDuration READ swipeDuration CONSTANT FINAL)

 public:
  using Animations::Animations;
  ~GestureAnim() override;

  /** The badge appears at once. */
  int duration() const override { return 0; }
  int waitDuration() const override { return 700; }
  virtual int holdDuration() const { return 400; }
  virtual int doubleTapWindow() const { return 300; }
  virtual int tapDuration() const { return 250; }
  virtual int scrubDelay() const { return 250; }
  virtual int swipeDuration() const { return 600; }
};

/**
 * The hold on a thumbnail that starts its preview, for a rub along it
 * (SceneThumbnail; the Image Board Helper's HOLD_MS).
 */
class RubAnim : public owl::presentation::style::Animations {
  Q_OBJECT
  QML_ELEMENT
  /** A still finger starts the preview after this, in ms. */
  Q_PROPERTY(int holdDuration READ holdDuration CONSTANT FINAL)

 public:
  using Animations::Animations;
  ~RubAnim() override;

  /** The preview starts at once. */
  int duration() const override { return 0; }
  virtual int holdDuration() const { return 200; }
};

/**
 * Quick events gathered into one (waitDuration): the keys of a search, the
 * moves of a drag, the frames of a scroll. Nothing moves.
 */
class PaceAnim : public owl::presentation::style::Animations {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("PaceAnim is abstract: use one of its kinds (ScrubPaceAnim…)")

 public:
  using Animations::Animations;
  ~PaceAnim() override;

  int duration() const override { return 0; }
};

/** The Home's search runs once typing pauses this long (HomeScreen). */
class SearchPaceAnim : public owl::presentation::style::PaceAnim {
  Q_OBJECT
  QML_ELEMENT

 public:
  using PaceAnim::PaceAnim;
  ~SearchPaceAnim() override;

  int waitDuration() const override { return 150; }
};

/**
 * A drag on the video seeks at most this often, and where it lifts
 * (UiMain's scrub): a seek per move would choke the decoder.
 */
class ScrubPaceAnim : public owl::presentation::style::PaceAnim {
  Q_OBJECT
  QML_ELEMENT

 public:
  using PaceAnim::PaceAnim;
  ~ScrubPaceAnim() override;

  int waitDuration() const override { return 150; }
};

/**
 * While its picture loads, a thumbnail looks this often whether it is still
 * on the screen (SceneThumbnail): a scroll moves no frame by itself.
 */
class ThumbCheckPaceAnim : public owl::presentation::style::PaceAnim {
  Q_OBJECT
  QML_ELEMENT

 public:
  using PaceAnim::PaceAnim;
  ~ThumbCheckPaceAnim() override;

  int waitDuration() const override { return 200; }
};

}  // namespace owl::presentation::style

#endif  // ANIMATIONS_H
