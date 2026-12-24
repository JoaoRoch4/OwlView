// SPDX-License-Identifier: BSD-3-Clause

#ifndef SOFTFRAMES_H
#define SOFTFRAMES_H

#include <QImage>
#include <QSize>
#include <QString>
#include <atomic>
#include <memory>
#include <optional>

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
  /** Where the video is read from, when it isn't a file with a name. */
  class Reader {
   public:
    virtual ~Reader() = default;
    [[nodiscard]] virtual qint64 size() const = 0;
    /** Up to most bytes at at; 0 at the end, -1 when they can't be had. */
    virtual qint64 read(qint64 at, char* to, qint64 most) = 0;
  };
  /**
   * How a frame is decoded: whole, for a thumbnail that stays; or quick, for
   * one a finger passes by: without the filter that smooths the blocks'
   * edges, not seen once scaled down. kWholeOneCore is kWhole on the calling
   * thread alone, for a video on every core at once (ThumbCache).
   */
  enum class Care { kWhole, kQuick, kWholeOneCore };

  explicit SoftFrames(const QString& path, Care care = Care::kWhole);
  explicit SoftFrames(std::unique_ptr<Reader> reader, Care care = Care::kQuick);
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
  /**
   * keyFrame() in two steps: goes to that key frame and says which it is (the
   * same for any time up to the next one), -1 for none; then decode() makes
   * its picture.
   */
  qint64 findKey(qint64 at_ms);
  QImage decode(QSize room);
  /** The key frame after the one at key, by the file's index; -1 unknown. */
  [[nodiscard]] qint64 keyAfter(qint64 key) const;
  /**
   * Whether the video is one picture that never changes (Stillness), read
   * from its start, none of it decoded; none when it can't be told, or gone
   * turned true. Of its own: findKey() goes elsewhere in the file.
   */
  std::optional<bool> isStill(const std::atomic<bool>& gone);
  /** Writes that frame to file as a JPEG; false, and no file, without one. */
  bool writeKeyFrame(qint64 at_ms, const QString& file, QSize room);

 private:
  struct State;
  /** path is empty with a reader. */
  void open(const QString& path, std::unique_ptr<Reader> reader, Care care);
  std::unique_ptr<State> state_;
};

}  // namespace owl::media::thumbs

#endif  // SOFTFRAMES_H
