// SPDX-License-Identifier: BSD-3-Clause

#ifndef SEEKPREVIEW_H
#define SEEKPREVIEW_H

#include <owl/external/qt/async/thread.h>
#include <qqmlregistration.h>

#include <QObject>
#include <QThread>
#include <QUrl>
#include <QWaitCondition>
#include <memory>

#include "threadsafety.h"

namespace owl::media::thumbs {

/**
 * The frame under the finger while it drags the seek bar: the key frame near
 * that time (fast: no decoding up to it), from a FrameGrabber kept open on
 * the media on a thread of its own (Android only), cached by second next to
 * the thumbnails. Only the latest time asked for is grabbed, so a quick drag
 * doesn't queue up; the grabber lets go of the file when the drag ends.
 */
class SeekPreview : public QObject {
  Q_OBJECT
  QML_ELEMENT
  /** The media on the player. */
  Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)
  /**
   * The frame for the time last asked for (a JPEG file); empty while there is
   * none.
   */
  Q_PROPERTY(QUrl frame READ frame NOTIFY frameChanged FINAL)

 public:
  explicit SeekPreview(QObject* parent = nullptr);
  ~SeekPreview() override;

  QUrl source() const { return source_; }
  void setSource(const QUrl& source);
  QUrl frame() const { return frame_; }

  /** The finger is at ms (videos only; nothing for others). */
  Q_INVOKABLE void request(qint64 ms);
  /** The drag ended. */
  Q_INVOKABLE void clear();

 signals:
  void sourceChanged();
  void frameChanged();

 private:
  void run(); /**< The grabbing thread. */

  std::unique_ptr<owl::async::thread<QThread>> thread_;
  QUrl source_;
  QUrl frame_;
  bool active_ = false; /**< Between the first request() and clear(). */

  owl::core::Mutex mutex_{
      "the seek preview"}; /**< Guards what follows, shared with the thread. */
  QWaitCondition wake_;
  QUrl wanted_source_;
  qint64 wanted_ms_ = -1; /**< -1: nothing to grab. */
  bool release_ = false;  /**< Let go of the open file. */
  bool quit_ = false;
};

}  // namespace owl::media::thumbs

#endif  // SEEKPREVIEW_H
