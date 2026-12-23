// SPDX-License-Identifier: BSD-3-Clause

#ifndef SOFTFRAMES_H
#define SOFTFRAMES_H

#include <QImage>
#include <QSize>
#include <QString>
#include <memory>

namespace owl::media::thumbs {

/**
 * Key frames of a local video decoded in software, by the app's FFmpeg (the
 * reduce engine's, Android only): FrameGrabber's fallback where Android's
 * MediaMetadataRetriever gives none. The retriever decodes on the hardware
 * decoder, which goes up to 1920 × 1088 here, and gave nothing past it: a 4K
 * or a 2560 × 1080 video had no thumbnail (the user's report of
 * 2026-11-18). The previews of an AV1 video come from here too on a phone
 * with no hardware decoder for it. It opens the file once for any number of
 * frames; use it on one thread, not the UI thread.
 */
class SoftFrames {
 public:
  explicit SoftFrames(const QString& path);
  ~SoftFrames();
  SoftFrames(const SoftFrames&) = delete;
  SoftFrames& operator=(const SoftFrames&) = delete;

  bool isOpen() const { return state_ != nullptr; }
  /** The video is AV1 (decoded here by dav1d). */
  bool isAv1() const;
  /**
   * The key frame at or before at_ms, turned as the video shows and scaled to
   * fit room (never up); null when there is none.
   */
  QImage keyFrame(qint64 at_ms, QSize room);
  /** Writes that frame to file as a JPEG; false, and no file, without one. */
  bool writeKeyFrame(qint64 at_ms, const QString& file, QSize room);

 private:
  struct State;
  std::unique_ptr<State> state_;
};

}  // namespace owl::media::thumbs

#endif  // SOFTFRAMES_H
