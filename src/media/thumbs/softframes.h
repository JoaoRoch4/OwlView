// SPDX-License-Identifier: BSD-3-Clause

#ifndef SOFTFRAMES_H
#define SOFTFRAMES_H

#include <QImage>
#include <QString>
#include <memory>

namespace owl::media::thumbs {

/**
 * Key frames of a local video decoded in software, by the app's FFmpeg (the
 * reduce engine's, Android only): FrameGrabber's fallback where Android's
 * MediaMetadataRetriever gives none. The retriever decodes on the hardware
 * decoder, which goes up to 1920 × 1088 here, and gave nothing past it: a 4K
 * or a 2560 × 1080 video had no thumbnail (the user's report of
 * 2026-11-18). It opens the file once for any number of frames; use it on one
 * thread, not the UI thread.
 */
class SoftFrames {
 public:
  explicit SoftFrames(const QString& path);
  ~SoftFrames();
  SoftFrames(const SoftFrames&) = delete;
  SoftFrames& operator=(const SoftFrames&) = delete;

  bool isOpen() const { return state_ != nullptr; }
  /**
   * The key frame at or before at_ms, scaled to fit max_side × max_side and
   * turned as the video shows; null when there is none.
   */
  QImage keyFrame(qint64 at_ms, int max_side);

 private:
  struct State;
  std::unique_ptr<State> state_;
};

}  // namespace owl::media::thumbs

#endif  // SOFTFRAMES_H
