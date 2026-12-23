// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/probe.hpp), adapted for the app.

#pragma once

#include <algorithm>
#include <cstdint>
#include <string>

namespace vreduce {

/**
 * What a source is: coded size, average frame rate (frames over duration) and
 * duration in seconds.
 */
struct VideoInfo {
  int w = 0;
  int h = 0;
  double fps = 0;
  double dur = 0;
  std::string codec;
  /** Two moments in alternate lines of each frame, as its stream says. */
  bool interlaced = false;
};

/** What a reduced video will be. */
struct OutputPlan {
  int w = 0;
  int h = 0;
  double fps = 0;
  int bitrate = 0;
};

/**
 * Whether the phone plays it smoothly, so no 1080p copy is offered: within
 * 2560x1088 in either orientation, and at most 652,800 macroblocks per second
 * (2560x1080 at 60). The limit was the decoder's 1920x1088 at 1080p60 until
 * 2026-11-16, when the user found 2560x1080 at 60 fps playing without a
 * stutter. The rate is rounded first: phones record at 60.03 or 59.94 fps.
 * Constant-evaluated where it can be: the cases below are checked as the app
 * compiles.
 */
constexpr bool fits(int w, int h, double fps) {
  constexpr int kLong = 2560, kShort = 1088;  // An ultrawide 1080p.
  constexpr std::int64_t kMacroblocksPerSecond = 652'800;
  const bool size_ok =
      (w <= kLong && h <= kShort) || (w <= kShort && h <= kLong);
  // 16x16 macroblocks per frame, partial ones counted whole.
  const std::int64_t macroblocks =
      std::int64_t{(w + 15) / 16} * ((h + 15) / 16);
  // Half away from zero, as std::round, which libc++ can't evaluate at
  // compile time yet.
  const auto rate = static_cast<std::int64_t>(fps < 0 ? fps - 0.5 : fps + 0.5);
  return size_ok && macroblocks * rate <= kMacroblocksPerSecond;
}
static_assert(fits(1920, 1080, 60.03));  // A phone's 1080p60.
static_assert(fits(1920, 1080, 59.94));
static_assert(fits(1080, 1920, 30));  // Tall.
static_assert(fits(1920, 1088, 60));
static_assert(fits(2560, 1080, 60));  // Ultrawide, the user's (2026-11-16).
static_assert(fits(2560, 1088, 60));  // Exactly the limit.
static_assert(fits(1080, 2560, 60));  // Tall.
static_assert(!fits(1920, 1080, 120));
static_assert(!fits(2560, 1080, 60.6));  // Rounds to 61.
static_assert(!fits(2560, 1080, 120));
static_assert(!fits(2880, 1080, 30));  // Wider than ultrawide.
static_assert(!fits(2560, 1440, 30));
static_assert(!fits(3840, 2160, 24));

/**
 * The reduced size (within a 16:9 box whose short side is `max_short`, so
 * 1920x1080 by default, turned for sources taller than wide; even sides),
 * frame rate (at most 60) and bitrate.
 */
OutputPlan plan_output(int w, int h, double fps, int max_short = 1080);

/**
 * The CBR target: 12 Mb/s above 30 fps, 8 Mb/s at 30 or less, scaled by area
 * against 1920x1080, never under 4 Mb/s. Twice what it was until 2026-12-23,
 * when the user saw pieces of earlier frames stay in the picture ("datamosh"):
 * the phone's encoder, with no B-frames, needs more than x264 would.
 */
constexpr int bitrate_for(int w, int h, double fps) {
  constexpr std::int64_t kReference = std::int64_t{1920} * 1080;
  const std::int64_t base = fps > 30 ? 12'000'000 : 8'000'000;
  const std::int64_t scaled = base * w * h / kReference;
  return static_cast<int>(std::max<std::int64_t>(scaled, 4'000'000));
}
static_assert(bitrate_for(1920, 1080, 60) == 12'000'000);
static_assert(bitrate_for(1920, 1080, 30) == 8'000'000);
static_assert(bitrate_for(1440, 1080, 30) == 6'000'000);
static_assert(bitrate_for(640, 360, 30) == 4'000'000);  // The floor.

}  // namespace vreduce
