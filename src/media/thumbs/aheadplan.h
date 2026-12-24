// SPDX-License-Identifier: BSD-3-Clause

#ifndef AHEADPLAN_H
#define AHEADPLAN_H

#include <QHash>
#include <QUrl>
#include <chrono>
#include <cstddef>
#include <optional>
#include <vector>

namespace owl::media::thumbs {

/**
 * Which thumbnails are made before a frame asks for them (the user,
 * 2026-12-22: "faz ele encodar texturas em segundo plano"): the gallery's,
 * outward from the one seen last, the one after it before the one before it.
 * Each is given once a run. Not thread-safe: ThumbService keeps it under its
 * mutex.
 */
class AheadPlan {
 public:
  struct Item {
    QUrl source;
    bool video = false; /**< It takes the video decoder. */
  };

  /** The gallery, in its order. What was given stays given. */
  void setGallery(std::vector<Item> gallery);
  /** source was asked for by a frame; one outside the gallery is ignored. */
  void seen(const QUrl& source);

  /** The nearest video, or other source, not given yet; empty: none left. */
  QUrl take(bool video);
  /** source again: it was given and not made. */
  void giveBack(const QUrl& source);
  /** The gallery's sources, in its order, given or not. */
  std::vector<QUrl> sources() const;
  /** Every one again (all the pages were removed). */
  void restart();

 private:
  std::vector<Item> gallery_;
  std::vector<bool> given_;         /**< By gallery_'s places. */
  QHash<QUrl, std::size_t> places_; /**< Where each is in gallery_. */
  std::size_t around_ = 0;
};

/** What decides whether a thumbnail may be made ahead now. */
struct AheadConditions {
  bool work_waiting = false; /**< Asked for, or a file to probe. */
  bool playing = false;      /**< It would take the decoder and the CPU. */
  bool quick = false;        /**< By an encoder that takes under a second. */
  bool on_screen = true;     /**< The app is. */
  /** The app left the screen, and it isn't charging or the GPU refused. */
  bool stopped_off_screen = false;
  int pages_waiting = 0; /**< Made, still to be written: 16 MB each. */
  /** The pages on the disk; none while they weren't counted yet. */
  std::optional<qint64> bytes;
  qint64 most_bytes = 0;
  std::chrono::milliseconds since_asked{0}; /**< The last frame's request. */
  std::chrono::milliseconds rest{0};        /**< Still to rest (a hot phone). */
};

/** A frame asked for less than this ago: the list may still be scrolling. */
inline constexpr std::chrono::milliseconds kAheadQuiet{3000};
/** With this many pages still to be written, none is made ahead. */
inline constexpr int kAheadPagesWaiting = 3;

/**
 * How long until one may be made: zero for now, none when only a change of
 * the conditions, which wakes the threads, can allow it.
 */
std::optional<std::chrono::milliseconds> aheadWait(
    const AheadConditions& conditions);

}  // namespace owl::media::thumbs

#endif  // AHEADPLAN_H
