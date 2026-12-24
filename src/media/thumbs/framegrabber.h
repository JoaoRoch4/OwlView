// SPDX-License-Identifier: BSD-3-Clause

#ifndef FRAMEGRABBER_H
#define FRAMEGRABBER_H

#include <QImage>
#include <QSize>
#include <QString>
#include <QUrl>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <memory>
#endif

namespace owl::media::thumbs {

#ifdef Q_OS_ANDROID
class SoftFrames;
#endif

/**
 * Still frames of one video (or an audio file's cover art), by Android's
 * MediaMetadataRetriever: it opens the source (a content:// or file URL, or an
 * https link) once for any number of frames. Where the retriever gives no
 * frame of a local file (past the hardware decoder), it is decoded on the CPU
 * (SoftFrames), and so are all the next ones; on a phone with no hardware
 * decoder for AV1, writeFrame(), the previews', goes straight to the CPU for
 * such a video. Elsewhere it opens nothing. Use it on one thread; it blocks
 * while it reads, so not on the UI thread.
 */
class FrameGrabber {
 public:
  explicit FrameGrabber(const QUrl& source);
  ~FrameGrabber();
  FrameGrabber(const FrameGrabber&) = delete;
  FrameGrabber& operator=(const FrameGrabber&) = delete;

  bool isOpen() const { return open_; }
  /** In ms; -1 when unknown. */
  qint64 durationMs() const { return duration_ms_; }
  /**
   * Writes the key frame nearest at_ms (fast: no decoding up to at_ms),
   * scaled to fit width × height, to file as a JPEG; false when there is none.
   */
  bool writeFrame(qint64 at_ms, const QString& file, int width, int height);
  /** Writes the embedded cover art (audio files) as it is stored. */
  bool writeCoverArt(const QString& file);
  /**
   * The video's size as shown (its rotation applied), from the metadata
   * without decoding anything; empty when unknown or no video.
   */
  QSize videoSize() const;
  /**
   * The average frame rate (frames over duration, from the metadata); 0 when
   * unknown.
   */
  double frameRate() const;
  /**
   * The key frame nearest at_ms, scaled to fit max_side × max_side, as an
   * image (ThumbService); null when there is none.
   */
  QImage frame(qint64 at_ms, int max_side);
  /**
   * frame() by the CPU, on this thread alone, never by the video decoder, of
   * which there are few: for a video on every core at once (ThumbCache). Null
   * where the app's FFmpeg can't, or the source isn't a local file.
   */
  QImage softFrame(qint64 at_ms, int max_side);
  /** The embedded cover art as an image; null when there is none. */
  QImage coverArt();

 private:
  bool open_ = false;
  qint64 duration_ms_ = -1;
#ifdef Q_OS_ANDROID
  QJniObject retriever_;
  QUrl source_;
  /** Opened the first time a local file's frame may need it. */
  std::unique_ptr<SoftFrames> soft_;
  /** The retriever gave no frame once: not asked again, it would only wait. */
  bool only_soft_ = false;
  /** soft_, opened if it wasn't; null for what is not a local file. */
  SoftFrames* soft();
#endif
};

}  // namespace owl::media::thumbs

#endif  // FRAMEGRABBER_H
