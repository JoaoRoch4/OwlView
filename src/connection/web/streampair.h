// SPDX-License-Identifier: BSD-3-Clause

#ifndef STREAMPAIR_H
#define STREAMPAIR_H

#include <QByteArray>
#include <QHash>
#include <QUrl>
#include <atomic>
#include <memory>
#include <optional>

#include "mp4pair.h"
#include "streamfetch.h"
#include "threadsafety.h"

namespace owl::connection::web {

/**
 * A video whose picture and sound are two files on the web, as the one the
 * player reads (Mp4Pair): each comes whole by a StreamFetch of its own, both at
 * once, and what is read here is taken from whichever has it. YouTube gives
 * anything past 360p this way (the user's list: "YouTube em HD").
 *
 * Two files that don't fit together say so before they are read, as a
 * StreamFetch's: look().refused.
 */
class StreamPair : public StreamSource {
 public:
  StreamPair(const QUrl& video, const QUrl& audio);
  StreamPair(const QUrl& video, const QUrl& audio,
             const StreamFetch::Options& options);

  /** The picture's address, which stands for both. */
  [[nodiscard]] const QUrl& url() const override { return video_->url(); }
  /** The picture's file, for who needs no sound (the seek bar's frames). */
  [[nodiscard]] std::shared_ptr<StreamFetch> picture() const override {
    return video_;
  }
  [[nodiscard]] Look look(qint64 at) const override OWL_EXCLUDES(mutex_);
  bool ready(const std::atomic<bool>& gone) override OWL_EXCLUDES(mutex_);
  qint64 read(qint64 at, char* to, qint64 most,
              const std::atomic<bool>& gone) override OWL_EXCLUDES(mutex_);
  void wake() override;

 private:
  /** A file's head; none when it isn't a fragmented MP4 or didn't come. */
  static std::optional<QByteArray> headOf(StreamFetch& file,
                                          const std::atomic<bool>& gone);
  /** Up to length bytes at at, as many as there are. */
  static QByteArray bytesOf(StreamFetch& file, qint64 at, qint64 length,
                            const std::atomic<bool>& gone);
  /** Where the sound's piece gives its track's number, in the pair; or -1. */
  qint64 idPlace(const Mp4Pair::Piece& piece, const std::atomic<bool>& gone)
      OWL_EXCLUDES(mutex_);

  std::shared_ptr<StreamFetch> video_;
  std::shared_ptr<StreamFetch> audio_;
  mutable owl::core::Mutex mutex_{"a video and its sound"};
  /** Once made it stays as it is: who read it may go on without the lock. */
  std::shared_ptr<const Mp4Pair> pair_ OWL_GUARDED_BY(mutex_);
  bool refused_ OWL_GUARDED_BY(mutex_) = false;
  /** idPlace()'s answers, by where the piece starts. */
  QHash<qint64, qint64> ids_ OWL_GUARDED_BY(mutex_);
};

}  // namespace owl::connection::web

#endif  // STREAMPAIR_H
