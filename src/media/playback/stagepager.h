// SPDX-License-Identifier: BSD-3-Clause

#ifndef STAGEPAGER_H
#define STAGEPAGER_H

#include <qqmlregistration.h>

#include <QObject>

namespace owl::media::playback {

/**
 * The player's pages: a finger that goes up or down (or sideways, on a
 * picture) takes the one on show along, the next or the previous one coming
 * behind it, and let go it turns or falls back (the user, 2026-12-24: "um
 * scroll infinito no modo visualização … daria para você passar por eles na
 * vertical e na horizontal"). Here is only where things are and what a finger
 * means; StagePages.qml draws it and runs the time.
 *
 * Sideways on a video is the seek's (VideoGestures): only a quick swipe turns
 * there, by turn().
 */
class StagePager : public QObject {
  Q_OBJECT
  QML_ELEMENT
  /** Off, no finger is taken. */
  Q_PROPERTY(
      bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged FINAL)
  /** What is on show is a picture: it is taken sideways too. */
  Q_PROPERTY(
      bool picture READ picture WRITE setPicture NOTIFY pictureChanged FINAL)
  /** The frame's size: how far a page goes. */
  Q_PROPERTY(qreal width READ width WRITE setWidth NOTIFY sizeChanged FINAL)
  Q_PROPERTY(qreal height READ height WRITE setHeight NOTIFY sizeChanged FINAL)
  /** Whether there is one to turn to, each way. */
  Q_PROPERTY(
      bool hasNext READ hasNext WRITE setHasNext NOTIFY aroundChanged FINAL)
  Q_PROPERTY(bool hasPrevious READ hasPrevious WRITE setHasPrevious NOTIFY
                 aroundChanged FINAL)
  /** How far the page on show is from its place, along the way it goes. */
  Q_PROPERTY(qreal position READ position WRITE setPosition NOTIFY moved FINAL)
  /** The same, across and down. */
  Q_PROPERTY(qreal x READ x NOTIFY moved FINAL)
  Q_PROPERTY(qreal y READ y NOTIFY moved FINAL)
  /** Up and down, not sideways. */
  Q_PROPERTY(bool vertical READ vertical NOTIFY moved FINAL)
  /** The one coming in: 1 the next, -1 the previous, 0 none. */
  Q_PROPERTY(int side READ side NOTIFY moved FINAL)
  /** Let go, on its way to goal: position is to go there, then arrive(). */
  Q_PROPERTY(bool settling READ settling NOTIFY settlingChanged FINAL)
  Q_PROPERTY(qreal goal READ goal NOTIFY settlingChanged FINAL)

 public:
  /** A finger moves this far before it is anyone's. */
  static constexpr qreal kSlop = 14;
  /** Past this much of the frame, a page let go turns. */
  static constexpr qreal kTurnShare = 0.22;
  /** Or, when the finger was this quick, past this distance. */
  static constexpr qreal kFlick = 40;
  static constexpr int kFlickMs = 600;
  /** With none to turn to, the page follows this much of the finger. */
  static constexpr qreal kResist = 0.25;

  using QObject::QObject;

  bool enabled() const { return enabled_; }
  void setEnabled(bool enabled);
  bool picture() const { return picture_; }
  void setPicture(bool picture);
  qreal width() const { return width_; }
  void setWidth(qreal width);
  qreal height() const { return height_; }
  void setHeight(qreal height);
  bool hasNext() const { return has_next_; }
  void setHasNext(bool has);
  bool hasPrevious() const { return has_previous_; }
  void setHasPrevious(bool has);

  qreal position() const { return position_; }
  void setPosition(qreal position);
  qreal x() const { return vertical_ ? 0 : position_; }
  qreal y() const { return vertical_ ? position_ : 0; }
  bool vertical() const { return vertical_; }
  int side() const { return side_; }
  bool settling() const { return settling_; }
  qreal goal() const { return goal_; }

  /**
   * A finger dx, dy from where it went down: true once it is this one's, and
   * from then on until release().
   */
  Q_INVOKABLE bool drag(qreal dx, qreal dy);
  /** It lifted, ms after it went down. */
  Q_INVOKABLE void release(int ms);
  /** It was taken away (a pinch began): the page falls back. */
  Q_INVOKABLE void cancel();
  /** Turns by itself, to the next (1) or the previous; false: can't. */
  Q_INVOKABLE bool turn(int step, bool vertical);
  /** position is at goal: turned(), if it was a turn, and back in place. */
  Q_INVOKABLE void arrive();

 signals:
  void enabledChanged();
  void pictureChanged();
  void sizeChanged();
  void aroundChanged();
  void moved();
  void settlingChanged();
  /** The page left: play the next (1) or the previous (-1) now. */
  void turned(int step);

 private:
  qreal extent() const { return vertical_ ? height_ : width_; }
  bool has(int side) const { return side > 0 ? has_next_ : has_previous_; }
  void settleAt(qreal goal);
  void rest();

  bool enabled_ = false;
  bool picture_ = false;
  bool has_next_ = false;
  bool has_previous_ = false;
  bool vertical_ = false;
  bool holding_ = false; /**< The finger is this one's. */
  bool settling_ = false;
  int side_ = 0;
  qreal width_ = 0;
  qreal height_ = 0;
  qreal position_ = 0;
  qreal goal_ = 0;
};

}  // namespace owl::media::playback

#endif  // STAGEPAGER_H
