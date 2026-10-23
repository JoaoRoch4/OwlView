// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/probe.cpp), adapted for the app.

#include "probe.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace vreduce {

namespace {

constexpr int max_long = 1920, max_short = 1088;  // the decoder's size limit
constexpr int ref_long = 1920,
              ref_short = 1080;  // the bitrate's reference size
constexpr double max_macroblocks_per_s = 489'600;
constexpr double max_fps = 60;

// Rounds to the nearest even number, at least 2.
int even(double x) {
  return std::max(2, 2 * static_cast<int>(std::lround(x / 2)));
}

}  // namespace

bool fits(int w, int h, double fps) {
  const bool size_ok =
      (w <= max_long && h <= max_short) || (w <= max_short && h <= max_long);
  // 16x16 macroblocks per frame, partial ones counted whole.
  const std::int64_t macroblocks =
      std::int64_t{(w + 15) / 16} * ((h + 15) / 16);
  return size_ok && static_cast<double>(macroblocks) * std::round(fps) <=
                        max_macroblocks_per_s;
}

OutputPlan plan_output(int w, int h, double fps, int short_side) {
  const int box_short = short_side;
  const int box_long =
      even(short_side * 16.0 / 9);  // 1080 -> 1920, 720 -> 1280
  const int box_w = w >= h ? box_long : box_short;
  const int box_h = w >= h ? box_short : box_long;
  const double f = std::min(
      {1.0, static_cast<double>(box_w) / w, static_cast<double>(box_h) / h});
  OutputPlan p{even(w * f), even(h * f), std::min(fps, max_fps), 0};
  p.bitrate = bitrate_for(p.w, p.h, p.fps);
  return p;
}

int bitrate_for(int w, int h, double fps) {
  const std::int64_t base = fps > 30 ? 6'000'000 : 4'000'000;
  const std::int64_t scaled =
      base * w * h / (std::int64_t{ref_long} * ref_short);
  return static_cast<int>(std::max<std::int64_t>(scaled, 2'000'000));
}

}  // namespace vreduce
