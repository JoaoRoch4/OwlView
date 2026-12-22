// SPDX-License-Identifier: BSD-3-Clause

#ifndef ANIMATEDPICTURE_H
#define ANIMATEDPICTURE_H

#include <qqmlregistration.h>

#include <QImage>
#include <QQuickItem>
#include <QSize>
#include <QTimer>
#include <QUrl>
#include <chrono>
#include <memory>

#include "owl/async/worker.h"

namespace owl::media::images {

struct Playback;

/**
 * An animated picture (GIF, WebP, AVIF) playing: its frames decoded by
 * owl::image on a worker thread, one ahead of the one shown, each scaled to
 * the item's pixels and drawn as a texture (the user, 2026-12-16: "faz o gif
 * rodar na thumbnail"; the viewer's, the plan's Task 8, is the same item).
 *
 * It plays only while it is visible inside the window and not paused, and
 * at most kMostPlaying at once, as the Image Board Helper's covers: the next
 * one waits for one to stop. Out of the window it lets its frames go (the
 * thumbnail under it shows again) and starts over when it comes back;
 * paused, it keeps its frame. A file whose name isn't an animated picture's
 * is never opened, and a still one (a WebP of one frame) is failed.
 */
class AnimatedPicture : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT

  /** The file; empty for none. */
  Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)
  /** Stopped on its frame (a viewer's tap). */
  Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged FINAL)
  /** Fills the item and cuts what is over (a tile), else fits inside it. */
  Q_PROPERTY(bool crop READ crop WRITE setCrop NOTIFY cropChanged FINAL)
  /** Whether it holds one of the places to play now. */
  Q_PROPERTY(bool playing READ playing NOTIFY playingChanged FINAL)
  /** A frame is drawn. */
  Q_PROPERTY(bool ready READ ready NOTIFY readyChanged FINAL)
  /** The file couldn't be played: unreadable, or no animation. */
  Q_PROPERTY(bool failed READ failed NOTIFY failedChanged FINAL)
  /** The animation's own size; empty until it opened. */
  Q_PROPERTY(QSize imageSize READ imageSize NOTIFY imageSizeChanged FINAL)

 public:
  /** How many play at once (the Image Board Helper's COVER_MAX_LIVE + 1). */
  static constexpr int kMostPlaying = 4;

  explicit AnimatedPicture(QQuickItem* parent = nullptr);
  ~AnimatedPicture() override;
  AnimatedPicture(const AnimatedPicture&) = delete;
  AnimatedPicture& operator=(const AnimatedPicture&) = delete;

  QUrl source() const { return source_; }
  void setSource(const QUrl& source);
  bool paused() const { return paused_; }
  void setPaused(bool paused);
  bool crop() const { return crop_; }
  void setCrop(bool crop);
  bool playing() const { return playing_; }
  bool ready() const { return !shown_.isNull(); }
  bool failed() const { return failed_; }
  QSize imageSize() const { return image_size_; }

 signals:
  void sourceChanged();
  void pausedChanged();
  void cropChanged();
  void playingChanged();
  void readyChanged();
  void failedChanged();
  void imageSizeChanged();

 protected:
  QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData* data) override;
  void geometryChange(const QRectF& now, const QRectF& before) override;
  void itemChange(ItemChange change, const ItemChangeData& value) override;

 private:
  // A frame from the worker: the picture, or nothing (the file failed).
  struct Decoded {
    QImage image;
    std::chrono::milliseconds duration{};
    QSize size;  // The animation's own size.
    int frames = 0;
    int loops = 0;
  };

  // Whether it should be playing now (a place aside).
  bool wanted() const;
  // Played as many times as the file asks (it stays on its last frame).
  bool finished() const;
  // Whether a pixel of it is inside its window.
  bool insideWindow() const;
  // Takes or gives back a place to play as wanted() says.
  void reconsider();
  // Lets the next one waiting play.
  static void wakeNext();
  void take();
  void give();
  // Asks the worker for the next frame (opening the file the first time).
  void decodeNext();
  void arrived(int generation, Decoded decoded);
  // Shows the frame decoded ahead, if its time came.
  void advance();
  // Drops the frames and what the worker holds: a new file, or off screen.
  void forget();
  void setFailed(bool failed);
  QSize box() const;

  QUrl source_;
  bool paused_ = false;
  bool crop_ = false;
  bool playing_ = false;
  bool failed_ = false;
  bool on_screen_ = false;
  QSize image_size_;
  QImage shown_;  // On screen.
  QImage ahead_;  // Decoded, waiting for its time.
  std::chrono::milliseconds ahead_duration_{};
  bool decoding_ = false;  // A frame is being decoded.
  bool due_ = false;       // The shown frame's time is over.
  bool fresh_ = false;     // shown_ isn't on the texture yet.
  int generation_ = 0;     // Bumped by forget(): late frames are dropped.
  int frames_ = 0;
  int loops_ = 0;
  int shown_count_ = 0;  // Frames shown since the start (for loops_).
  QTimer frame_timer_;   // The shown frame's time.
  QTimer look_timer_;    // Whether it is inside the window.
  std::shared_ptr<Playback> playback_;  // Touched only on the worker.
  // Last: destroyed first, joining the thread before the rest goes.
  owl::async::Worker worker_{"gif"};
};

}  // namespace owl::media::images

#endif  // ANIMATEDPICTURE_H
