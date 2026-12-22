// SPDX-License-Identifier: BSD-3-Clause

#ifndef VIDEOCOVER_H
#define VIDEOCOVER_H

#include <qqmlregistration.h>

#include <QObject>
#include <QUrl>

namespace owl::media::playback {

/**
 * A video's thumbnail over the frame from the moment it is chosen until its
 * first frame decodes, so a swipe from one video to the next shows the next
 * one's picture at once instead of black (the user, 2026-12-20: "para ela
 * não ficar piscando quando você dá swipe"). PlayerSession says when to wait
 * and passes on the video sink's frames.
 */
class VideoCover : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("PlayerSession's.")
  /** The thumbnail to show; empty once a frame came, or for a picture. */
  Q_PROPERTY(QUrl source READ source NOTIFY sourceChanged FINAL)

 public:
  using QObject::QObject;

  [[nodiscard]] QUrl source() const { return source_; }

  /** A video was chosen: its thumbnail until a frame comes. */
  void waitFor(const QUrl& thumbnail);
  /**
   * The sink showed a frame; valid is false for the empty one a player
   * sends when its source changes, which is no frame of the new video.
   */
  void frame(bool valid);
  /** Nothing to cover: a picture on show, or nothing. */
  void clear();

 signals:
  void sourceChanged();

 private:
  void set(const QUrl& source);

  QUrl source_;
};

}  // namespace owl::media::playback

#endif  // VIDEOCOVER_H
