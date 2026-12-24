// SPDX-License-Identifier: BSD-3-Clause

#ifndef BUFFERGATE_H
#define BUFFERGATE_H

#include <QtTypes>

namespace owl::media::playback {

/**
 * When a video that is still coming from the web plays, and when it waits
 * (the user, 2026-12-24: "ele espera um pouco para ter buffer"). One long
 * wait is better than many short ones: before it plays it wants enough ahead
 * to reach the end with what will still come meanwhile, at the pace it comes.
 * On a slow network that would take too long, so there is a most to wait for,
 * which doubles each time it ran dry.
 */
class BufferGate {
 public:
  /** All in the video's own time. */
  struct Look {
    qint64 ahead_ms = 0; /**< Came already, past where it plays. */
    qint64 left_ms = 0;  /**< From where it plays to the end. */
    double pace = 0;     /**< Video that comes in a second, in seconds. */
    double rate = 1;     /**< Video that plays in a second (2 at 2x). */
  };

  /** Below this ahead (a second of watching), it stops to wait. */
  static constexpr qint64 kDryMs = 1500;
  /** The least and, at first, the most to wait for. */
  static constexpr qint64 kLeastMs = 5000;
  static constexpr qint64 kMostMs = 30000;

  /** How much ahead it wants before it plays. */
  [[nodiscard]] qint64 wanted(const Look& look) const;
  [[nodiscard]] bool enough(const Look& look) const;
  [[nodiscard]] static bool dry(const Look& look);
  /** It ran dry while it played: the next wait may be twice as long. */
  void ranDry() { most_ms_ *= 2; }
  /** Another video. */
  void reset() { most_ms_ = kMostMs; }

 private:
  qint64 most_ms_ = kMostMs;
};

}  // namespace owl::media::playback

#endif  // BUFFERGATE_H
