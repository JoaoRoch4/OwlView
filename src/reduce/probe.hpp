// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/probe.hpp), adapted for the app.

#pragma once

#include <algorithm>
#include <cstdint>
#include <string>

namespace vreduce {

// What a source is: coded size, average frame rate (frames over duration) and
// duration in seconds.
struct VideoInfo {
  int w = 0;
  int h = 0;
  double fps = 0;
  double dur = 0;
  std::string codec;
};

// What a reduced video will be.
struct OutputPlan {
  int w = 0;
  int h = 0;
  double fps = 0;
  int bitrate = 0;
};

// Whether the phone's hardware decoder plays it: within 1920x1088 in either
// orientation, and at most 489,600 macroblocks per second (1080p60). The
// rate is rounded first: 1080p60 is exactly the limit, and phones record at
// 60.03 or 59.94 fps. Constant-evaluated where it can be: the cases below
// are checked as the app compiles.
constexpr bool fits(int w, int h, double fps) {
  constexpr int kLong = 1920, kShort = 1088;  // The decoder's size limit.
  constexpr std::int64_t kMacroblocksPerSecond = 489'600;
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
static_assert(fits(1920, 1088, 60));  // Exactly the limit.
static_assert(!fits(1920, 1080, 120));
static_assert(!fits(1920, 1080, 60.6));  // Rounds to 61.
static_assert(!fits(2560, 1440, 30));
static_assert(!fits(3840, 2160, 24));

// The reduced size (within a 16:9 box whose short side is `max_short`, so
// 1920x1080 by default, turned for sources taller than wide; even sides),
// frame rate (at most 60) and bitrate.
OutputPlan plan_output(int w, int h, double fps, int max_short = 1080);

// Spike 1's CBR target: 6 Mb/s above 30 fps, 4 Mb/s at 30 or less, scaled by
// area against 1920x1080, never under 2 Mb/s.
constexpr int bitrate_for(int w, int h, double fps) {
  constexpr std::int64_t kReference = std::int64_t{1920} * 1080;
  const std::int64_t base = fps > 30 ? 6'000'000 : 4'000'000;
  const std::int64_t scaled = base * w * h / kReference;
  return static_cast<int>(std::max<std::int64_t>(scaled, 2'000'000));
}
static_assert(bitrate_for(1920, 1080, 60) == 6'000'000);
static_assert(bitrate_for(1920, 1080, 30) == 4'000'000);
static_assert(bitrate_for(1440, 1080, 30) == 3'000'000);  // Seen 2026-10-18.
static_assert(bitrate_for(640, 360, 30) == 2'000'000);    // The floor.

}  // namespace vreduce
