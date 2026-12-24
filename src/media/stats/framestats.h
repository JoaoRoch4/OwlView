// SPDX-License-Identifier: BSD-3-Clause

#ifndef FRAMESTATS_H
#define FRAMESTATS_H

#include <QtTypes>
#include <array>
#include <cstddef>

#include "threadsafety.h"

namespace owl::media::stats {

/**
 * The video's frames as they reach the screen (the user, 2026-12-24: "quantos
 * frames ele está rodando, quantos frames foram perdidos"). Three threads use
 * it: FFmpeg's hands each frame over (decoded()), the render thread takes the
 * newest one for the screen (synced()), and the graph and the GUI thread read.
 *
 * Qt Multimedia never skips a frame: a late one is handed over at once, right
 * before the next, and the window only draws the newest. So a lost frame is
 * one that another took the place of before the window drew it. A seek's
 * frames don't count: they don't follow one another.
 *
 * Times are the caller's, in ns of any steady clock.
 */
class FrameStats {
 public:
  /** The graph's bars: the newest frames, 2 s of a 60 fps video. */
  static constexpr int kKept = 120;

  struct Counts {
    qint64 decoded = 0; /**< Handed over while it played. */
    qint64 lost = 0;    /**< Of those, never drawn. */
    double fps = 0;     /**< Drawn per second, over the last second. */

    friend bool operator==(const Counts&, const Counts&) = default;
  };

  /** How long each frame stayed on the screen, the oldest first. */
  struct Graph {
    std::array<float, kKept> ms{};
    int count = 0;
    float target_ms = 0; /**< How long each should; 0 when unknown. */
    float late_ms = 0;   /**< One that stayed longer is late; 0: none is. */
  };

  /** Another video: everything from zero. */
  void restart();
  /** Only what plays is counted: a pause is not a slow frame. */
  void setPlaying(bool playing);
  /**
   * How long a frame should stay on the screen, and how long the screen shows
   * one picture, in ms; 0 for what is unknown. A frame stays for whole
   * refreshes: at 24 fps on 60 Hz, two or three of them, none late.
   */
  void setTarget(double frame_ms, double refresh_ms);

  /**
   * The decoder handed a frame over. start_us: its place in the video, -1
   * when it doesn't say.
   */
  void decoded(qint64 start_us);
  /** The window took what there was to draw. */
  void synced(qint64 now_ns);

  Counts counts(qint64 now_ns) const;
  Graph graph() const;

 private:
  /** The i-th newest frame's time on the screen, in ns. */
  qint64 newest(int i) const OWL_REQUIRES(mutex_);

  mutable owl::core::Mutex mutex_;
  bool playing_ OWL_GUARDED_BY(mutex_) = false;
  double target_ms_ OWL_GUARDED_BY(mutex_) = 0;
  double late_ms_ OWL_GUARDED_BY(mutex_) = 0;
  qint64 decoded_ OWL_GUARDED_BY(mutex_) = 0;
  qint64 lost_ OWL_GUARDED_BY(mutex_) = 0;
  /** A frame handed over that the window hasn't taken yet, and its place. */
  bool waiting_ OWL_GUARDED_BY(mutex_) = false;
  qint64 waiting_us_ OWL_GUARDED_BY(mutex_) = -1;
  /** When the frame on the screen came to it; -1 for none since a pause. */
  qint64 drawn_ns_ OWL_GUARDED_BY(mutex_) = -1;
  /** A ring: written at next_, count_ of them in use. */
  std::array<qint64, kKept> stayed_ns_ OWL_GUARDED_BY(mutex_){};
  std::size_t next_ OWL_GUARDED_BY(mutex_) = 0;
  int count_ OWL_GUARDED_BY(mutex_) = 0;
};

}  // namespace owl::media::stats

#endif  // FRAMESTATS_H
