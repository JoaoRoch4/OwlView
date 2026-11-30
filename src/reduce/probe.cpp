// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/probe.cpp), adapted for the app.

#include "probe.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace vreduce {

namespace {

constexpr double max_fps = 60;

/** Rounds to the nearest even number, at least 2. */
int even(double x) {
  return std::max(2, 2 * static_cast<int>(std::lround(x / 2)));
}

}  // namespace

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

}  // namespace vreduce
