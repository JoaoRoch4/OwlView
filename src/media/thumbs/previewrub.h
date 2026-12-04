// SPDX-License-Identifier: BSD-3-Clause

#ifndef PREVIEWRUB_H
#define PREVIEWRUB_H

#include <qqmlregistration.h>

#include <QObject>
#include <QTimer>

namespace owl::media::thumbs {

/**
 * A held thumbnail's video moved by the finger: the Image Board Helper's
 * rub (holdRub, the user's request of 2026-11-16). Sliding sideways moves
 * the video, to the right forward, to the left back, from wherever it is.
 * The sensitivity follows the finger and the video (the user's request of
 * 2026-11-18; until then the card spanned at most 2 min): from where a
 * slide starts, the way to the right edge of the span (the card's width,
 * x counted from its left edge) is what is left of the video, and the way
 * to the left edge what came before, so both ends are always in reach.
 * While the finger moves
 * the video waits paused, sought at most every 100 ms; once it rests
 * 250 ms, the exact frame, and the video plays on from there (rested); the
 * next slide starts from that place. A tremble within 8 px moves nothing.
 * SceneThumbnail hands it the finger and the player's numbers, and acts on
 * its signals.
 */
class PreviewRub : public QObject {
  Q_OBJECT
  QML_ELEMENT
  /** The width under the finger, its left edge at x 0, in px. */
  Q_PROPERTY(qreal span READ span WRITE setSpan NOTIFY spanChanged FINAL)
  /** The video's length and where it plays now, in ms (the player's). */
  Q_PROPERTY(qint64 duration READ duration WRITE setDuration NOTIFY
                 durationChanged FINAL)
  Q_PROPERTY(qint64 position READ position WRITE setPosition NOTIFY
                 positionChanged FINAL)
  /** Moving the video now: it waits paused on target. */
  Q_PROPERTY(bool active READ active NOTIFY activeChanged FINAL)
  Q_PROPERTY(qint64 target READ target NOTIFY targetChanged FINAL)

 public:
  explicit PreviewRub(QObject* parent = nullptr);

  qreal span() const { return span_; }
  void setSpan(qreal span);
  qint64 duration() const { return duration_; }
  void setDuration(qint64 duration);
  qint64 position() const { return position_; }
  void setPosition(qint64 position);
  bool active() const { return active_; }
  qint64 target() const { return target_; }

  /** The finger down at x (px). */
  Q_INVOKABLE void press(qreal x);
  /** The finger at x. */
  Q_INVOKABLE void move(qreal x);
  /** The finger up. */
  Q_INVOKABLE void lift();

 signals:
  void spanChanged();
  void durationChanged();
  void positionChanged();
  void activeChanged();
  void targetChanged();
  /** A rub starts: the video pauses. */
  void begun();
  /**
   * Where the video goes while the finger moves (the nearest frame will do).
   */
  void seekRequested(qint64 position_ms);
  /** The finger rests: the exact frame at position_ms, then play. */
  void rested(qint64 position_ms);
  /** The finger lifted mid-rub: the exact frame at position_ms. */
  void lifted(qint64 position_ms);

 private:
  void setActive(bool active);
  void seekNow();
  /** Where the finger at x takes the video, unclamped. */
  qint64 targetAt(qreal x) const;

  qreal span_ = 0;
  qint64 duration_ = 0;
  qint64 position_ = 0;
  bool active_ = false;
  qint64 target_ = 0;
  qreal from_x_ =
      0; /**< Where the finger was when this rub began, or rested. */
  qint64 from_ms_ = 0; /**< The video's place then. */
  qreal last_x_ = 0;   /**< The finger now. */
  bool seek_pending_ = false;
  QTimer seek_timer_; /**< One seek per interval. */
  QTimer rest_timer_; /**< The finger still this long: a rest. */
};

}  // namespace owl::media::thumbs

#endif  // PREVIEWRUB_H
