// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/probe.hpp), adapted for the app.

#pragma once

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
// 60.03 or 59.94 fps.
bool fits(int w, int h, double fps);

// The reduced size (within a 16:9 box whose short side is `max_short`, so
// 1920x1080 by default, turned for sources taller than wide; even sides),
// frame rate (at most 60) and bitrate.
OutputPlan plan_output(int w, int h, double fps, int max_short = 1080);

// Spike 1's CBR target: 6 Mb/s above 30 fps, 4 Mb/s at 30 or less, scaled by
// area against 1920x1080, never under 2 Mb/s.
int bitrate_for(int w, int h, double fps);

}  // namespace vreduce
