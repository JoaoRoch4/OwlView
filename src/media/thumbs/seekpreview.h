// SPDX-License-Identifier: BSD-3-Clause

#ifndef SEEKPREVIEW_H
#define SEEKPREVIEW_H

#include <owl/external/qt/async/thread.h>
#include <qqmlregistration.h>

#include <QImage>
#include <QObject>
#include <QPointer>
#include <QQuickImageProvider>
#include <QSize>
#include <QString>
#include <QThread>
#include <QUrl>
#include <QWaitCondition>
#include <memory>

#include "streamfetch.h"
#include "threadsafety.h"

namespace owl::media::playback {
class StreamBuffer;
}  // namespace owl::media::playback

namespace owl::media::thumbs {

/**
 * The frame under the finger while it drags the seek bar, or the video itself:
 * the key frame at that time, from a decoder kept open on a thread of its own
 * (SoftFrames; Android's own reader for what that can't open), and in memory
 * only (the user, 2026-12-24: "ele tá muito lento ainda, coloca uns 30
 * milissegundos"; each frame opened a decoder and went through a file
 * before). Only the latest time asked for is decoded, so a quick drag doesn't
 * queue up, and a time whose key frame was just shown costs nothing. A video
 * from the web is read through what came of it (StreamSide). The decoder
 * stays open for a while after a drag, for the next one.
 */
class SeekPreview : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_MOC_INCLUDE("streambuffer.h")
  /** The media on the player. */
  Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)
  /** What brings it, when it comes from the web (PlayerSession::stream). */
  Q_PROPERTY(owl::media::playback::StreamBuffer* stream READ stream WRITE
                 setStream NOTIFY streamChanged FINAL)
  /**
   * The frame for the time last asked for (`image://seek/<n>`); empty while
   * there is none.
   */
  Q_PROPERTY(QUrl frame READ frame NOTIFY frameChanged FINAL)

 public:
  explicit SeekPreview(QObject* parent = nullptr);
  ~SeekPreview() override;

  QUrl source() const { return source_; }
  void setSource(const QUrl& source);
  owl::media::playback::StreamBuffer* stream() const;
  void setStream(owl::media::playback::StreamBuffer* stream);
  QUrl frame() const { return frame_; }

  /** The finger is at ms (videos only; nothing for others). */
  Q_INVOKABLE void request(qint64 ms);
  /** The drag ended. */
  Q_INVOKABLE void clear();

 signals:
  void sourceChanged();
  void streamChanged();
  void frameChanged();

 private:
  /** What to read the frames from. */
  struct Media {
    QUrl source;
    std::shared_ptr<owl::connection::web::StreamFetch> fetch;
  };
  /** The decoder open on one Media, the thread's. */
  class Frames;

  void run(); /**< The decoding thread. */
  /** On the GUI thread: image is the frame to show now. */
  void show(const QUrl& source, const QImage& image);

  std::unique_ptr<owl::async::thread<QThread>> thread_;
  QUrl source_;
  QPointer<owl::media::playback::StreamBuffer> stream_;
  QUrl frame_;
  bool active_ = false; /**< Between the first request() and clear(). */

  owl::core::Mutex mutex_{
      "the seek preview"}; /**< Guards what follows, shared with the thread. */
  QWaitCondition wake_;
  Media wanted_ OWL_GUARDED_BY(mutex_);
  qint64 wanted_ms_ OWL_GUARDED_BY(mutex_) = -1; /**< -1: nothing to do. */
  bool release_ OWL_GUARDED_BY(mutex_) = false;  /**< Let go of the video. */
  bool quit_ OWL_GUARDED_BY(mutex_) = false;
  /** The read under way from the web: ended by a release or the end. */
  std::shared_ptr<owl::connection::web::StreamSide> reading_
      OWL_GUARDED_BY(mutex_);
};

/** `image://seek/<n>`: SeekPreview's frame, straight from memory. */
class SeekProvider : public QQuickImageProvider {
 public:
  SeekProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
  QImage requestImage(const QString& id, QSize* size,
                      const QSize& requested) override;
};

}  // namespace owl::media::thumbs

#endif  // SEEKPREVIEW_H
