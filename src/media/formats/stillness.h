// SPDX-License-Identifier: BSD-3-Clause

#ifndef STILLNESS_H
#define STILLNESS_H

#include <algorithm>
#include <cstdint>
#include <optional>

namespace owl::media::formats {

/**
 * Whether a video is one picture that never changes, a song's cover put in a
 * video (the user, 2026-12-24: "faz o player detectar quando o vídeo tem um
 * frame só"), told by the sizes of its packets alone: nothing is decoded.
 *
 * Such a video has a single frame, or it repeats the same one, as YouTube
 * makes them. Then every key frame (a whole picture) weighs the same, and the
 * frames between them, which only say what changed, say nothing: a few tens
 * of bytes. Anything that moves shows in either within the first packets.
 */
class Stillness {
 public:
  /** As much video as is looked at before it is called still. */
  static constexpr std::int64_t kEnoughMs = 60'000;
  /** A repeated picture is believed from here on, when the video ends. */
  static constexpr std::int64_t kLeastMs = 5'000;

  /** The next packet, in the file's order; false: it moves, no need of more. */
  bool take(std::int64_t bytes, bool key, std::int64_t at_ms) {
    ++packets_;
    last_ms_ = std::max(last_ms_, at_ms);
    if (key) {
      since_key_ = 0;
      ++keys_;
      // The first one is made before the encoder knows the video: it may
      // weigh otherwise. The rest are the same picture, or they aren't.
      if (keys_ == 2) key_bytes_ = bytes;
      if (keys_ > 2) {
        moves_ = std::max(bytes, key_bytes_) - std::min(bytes, key_bytes_) >
                 key_bytes_ / kKeySlack;
      } else if (keys_ == 1) {
        key_bytes_ = bytes;
      }
      return !moves_;
    }
    // Right after a key frame the encoder still touches up the picture.
    if (++since_key_ <= kTouchUps) return true;
    // And up to the second one it still brings the first up to its best.
    const std::int64_t change = keys_ < 2 ? kFirstChange : kChange;
    moves_ = bytes > std::max(kNothing, key_bytes_ / change);
    return !moves_;
  }

  /** Enough of it was seen: stop reading. */
  [[nodiscard]] bool enough() const { return last_ms_ >= kEnoughMs; }

  /** The verdict; none for no packet, or too few to tell. */
  [[nodiscard]] std::optional<bool> still() const {
    if (packets_ == 0) return std::nullopt;
    if (moves_) return false;
    if (packets_ == 1 || last_ms_ >= kLeastMs) return true;
    return std::nullopt;
  }

 private:
  static constexpr int kTouchUps = 12;
  static constexpr std::int64_t kKeySlack = 20;    /**< 5 % of a key frame. */
  static constexpr std::int64_t kChange = 200;     /**< 0.5 % of a key frame. */
  static constexpr std::int64_t kFirstChange = 50; /**< 2 %. */
  static constexpr std::int64_t kNothing = 150;    /**< Bytes. */

  std::int64_t packets_ = 0;
  std::int64_t keys_ = 0;
  std::int64_t key_bytes_ = 0;
  std::int64_t last_ms_ = 0;
  int since_key_ = 0;
  bool moves_ = false;
};

}  // namespace owl::media::formats

#endif  // STILLNESS_H
