// SPDX-License-Identifier: BSD-3-Clause

#ifndef STAGESTRIP_H
#define STAGESTRIP_H

#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QRectF>
#include <QUrl>
#include <QVariantAnimation>

#include "playqueue.h"

namespace owl::media::playback {

/**
 * The player's strip: what plays and what is around it in its queue, glued
 * one to the other and scrolled freely, up and down or sideways (the user,
 * 2026-12-24: "um scroll infinito no modo visualização … na vertical e na
 * horizontal", "uma grudada na outra. Não é uma só indo para a tela"). Each
 * is whole in the frame, as the player always showed it, so with the strip at
 * rest nothing looks different; a long picture (isLongAspect) is as wide as
 * the frame and as tall as it is.
 *
 * It goes one way at a time, up and down or sideways, which `vertical` says
 * and a finger never changes (the user, 2026-12-26: "para ir para vertical ou
 * para horizontal tinha que ter um toggle, não é mexendo o dedo").
 *
 * This is a model of the few near the screen. The entry on show is the
 * queue's current one: it lies where it always did, and the others are placed
 * from it; stripX/stripY moves them all. Let go, the strip runs on as a list
 * does (a constant deceleration, which is an OutQuad over the time it takes),
 * and where it stops, the entry in the middle is the one to play: chosen().
 * The animation is its own, not QML's: there, the handler that started it ran
 * before the bindings that told it the new goal, and each throw went to where
 * the last one had ended (2026-12-26).
 */
class StageStrip : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  /** What it is a strip of. */
  Q_PROPERTY(owl::library::playlist::PlayQueue* queue READ queue WRITE setQueue
                 NOTIFY queueChanged FINAL)
  /** Off: the entry on show alone, in its place. */
  Q_PROPERTY(
      bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged FINAL)
  /** It goes up and down; false: sideways. */
  Q_PROPERTY(bool vertical READ vertical WRITE setVertical NOTIFY
                 verticalChanged FINAL)
  /** The strip stays where it is and takes no finger (zoomed in). */
  Q_PROPERTY(bool locked READ locked WRITE setLocked NOTIFY lockedChanged FINAL)
  /** The frame. */
  Q_PROPERTY(qreal width READ width WRITE setWidth NOTIFY frameChanged FINAL)
  Q_PROPERTY(qreal height READ height WRITE setHeight NOTIFY frameChanged FINAL)
  /** The shape of what is on show, as the player reads it; 0 unknown. */
  Q_PROPERTY(double shownAspect READ shownAspect WRITE setShownAspect NOTIFY
                 frameChanged FINAL)
  /** What is on show is a video: a slow drag sideways is its seek's. */
  Q_PROPERTY(bool seeks READ seeks WRITE setSeeks NOTIFY seeksChanged FINAL)
  /** The lists' own: Config's. */
  Q_PROPERTY(qreal deceleration MEMBER deceleration_ FINAL)
  Q_PROPERTY(qreal topSpeed MEMBER top_speed_ FINAL)

  /** Where the strip is, with the entry on show. */
  Q_PROPERTY(qreal stripX READ stripX NOTIFY moved FINAL)
  Q_PROPERTY(qreal stripY READ stripY NOTIFY moved FINAL)
  /** Let go and still running. */
  Q_PROPERTY(bool settling READ settling NOTIFY settlingChanged FINAL)

 public:
  enum Role {
    kRowRole = Qt::UserRole + 1, /**< Its row in the queue. */
    kPlaceRole,                  /**< Where it is, from the frame at rest. */
    kPictureRole,                /**< The file, of a picture. */
    kCoverRole,                  /**< The thumbnail, of anything else. */
    kLongRole,                   /**< Drawn in strips, at its full height. */
  };

  /** A finger moves this far before it is the strip's. */
  static constexpr qreal kSlop = 14;
  /** Slower than this (px/s), the strip stays where it was let go. */
  static constexpr qreal kStill = 60;
  /** Past an end, it follows this much of the finger. */
  static constexpr qreal kResist = 0.25;
  /** Going to a neighbour or back from past an end. */
  static constexpr int kGlideMs = 260;

  explicit StageStrip(QObject* parent = nullptr);

  int rowCount(const QModelIndex& parent = {}) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  owl::library::playlist::PlayQueue* queue() const { return queue_; }
  void setQueue(owl::library::playlist::PlayQueue* queue);
  bool enabled() const { return enabled_; }
  void setEnabled(bool enabled);
  bool vertical() const { return vertical_; }
  void setVertical(bool vertical);
  bool locked() const { return locked_; }
  void setLocked(bool locked);
  qreal width() const { return width_; }
  void setWidth(qreal width);
  qreal height() const { return height_; }
  void setHeight(qreal height);
  double shownAspect() const { return shown_aspect_; }
  void setShownAspect(double aspect);
  bool seeks() const { return seeks_; }
  void setSeeks(bool seeks);

  /** Where the strip is, along the way it goes: 0 at rest. */
  qreal along() const { return along_; }
  qreal stripX() const { return vertical_ ? 0 : along_; }
  qreal stripY() const { return vertical_ ? along_ : 0; }
  bool settling() const { return settling_; }
  /** Where it runs to, and in how long. */
  qreal goal() const { return goal_; }
  int settleMs() const { return running_.duration(); }

  /**
   * A finger (dx, dy) from where it went down, ms after it did: true once it
   * is the strip's (it goes the strip's way), and from then on until
   * release().
   */
  Q_INVOKABLE bool drag(qreal dx, qreal dy, int ms);
  /** It lifted: the strip runs on, or stays. */
  Q_INVOKABLE void release(int ms);
  /** A finger on a running strip: it stops there, nothing chosen yet. */
  Q_INVOKABLE void halt();
  /**
   * The strip stopped: the entry in the middle is chosen(). Past an end, it
   * goes back to it first.
   */
  Q_INVOKABLE void arrive();
  /** To the next one (1) or the one before (-1); false: none. */
  Q_INVOKABLE bool step(int by);
  /**
   * A quick swipe sideways, to the next one (1) or the one before (-1): true
   * when that was the strip's to answer. One that goes up and down does by
   * staying.
   */
  Q_INVOKABLE bool swiped(int by);

 signals:
  void queueChanged();
  void enabledChanged();
  void verticalChanged();
  void lockedChanged();
  void frameChanged();
  void seeksChanged();
  void moved();
  void settlingChanged();
  /** The strip stopped on this row of the queue: play it. */
  void chosen(int row);

 private:
  struct Item {
    int row = -1;
    QRectF place;
    QUrl picture;
    QUrl cover;
    bool tall = false;
    bool operator==(const Item&) const = default;
  };
  /** From the frame's start to each item's, and its length, along the way. */
  struct Span {
    qreal start = 0;
    qreal length = 0;
    qreal end() const { return start + length; }
  };

  qreal extent() const { return vertical_ ? height_ : width_; }
  int count() const { return queue_ ? queue_->count() : 0; }
  /** The size it has in the frame. */
  QSizeF sizeOf(int row) const;
  bool isTall(int row) const;
  double aspectOf(int row) const;
  qreal lengthOf(int row) const;
  Span spanOf(int row) const;
  /** The span of the entry on show, at rest. */
  Span shownSpan() const;
  Item itemAt(int row, const Span& span) const;
  /** How far along_ may go: the first and the last one at rest. */
  qreal least() const;
  qreal most() const;
  /** along, or the end it is past. */
  qreal within(qreal along) const;
  /** The row in the middle of the frame. */
  int middle() const;
  /** The items near the frame, made again; the ones still near kept. */
  void lay();
  /** The same after a shape or the frame changed: what shows stays put. */
  void layAgain();
  /** along_ counted from elsewhere, and all that is counted with it. */
  void shift(qreal by);
  void settleAt(qreal goal, int ms);
  /** A part (0 to 1) of the way to the goal. */
  void runTo(qreal part);
  void currentMoved();
  void rest();

  QPointer<owl::library::playlist::PlayQueue> queue_;
  QList<QMetaObject::Connection> connections_;
  QList<Item> items_;
  int shown_ = -1; /**< The queue's current row, `along` counts from it. */
  bool enabled_ = false;
  bool locked_ = false;
  bool seeks_ = false;
  bool vertical_ = true;
  bool holding_ = false; /**< The finger is the strip's. */
  bool settling_ = false;
  qreal width_ = 0;
  qreal height_ = 0;
  double shown_aspect_ = 0;
  qreal deceleration_ = 700;
  qreal top_speed_ = 6000;
  qreal along_ = 0;
  qreal grabbed_ = 0; /**< along_ as the finger took it. */
  qreal from_ = 0;    /**< And as it was let go. */
  qreal goal_ = 0;
  QVariantAnimation running_; /**< From 0 to 1: runTo(). */
  /** The finger's last places and times, for its speed. */
  struct Sample {
    int ms = 0;
    qreal gone = 0;
  };
  QList<Sample> samples_;
};

}  // namespace owl::media::playback

#endif  // STAGESTRIP_H
