// SPDX-License-Identifier: BSD-3-Clause

#include "framepacing.h"

#include <algorithm>
#include <cmath>

namespace owl::media::playback::framepacing {

namespace {

constexpr double kNsPerSecond = 1e9;
constexpr double kUnknownRefreshHz = 60;
/** Above this a "rate" is a timebase (FFmpeg's 1000 or 90000), not frames. */
constexpr double kMaxVideoFps = 240;
/**
 * How far from whole a multiple may be: 23.976 fps × 5 is 119.88 Hz, which
 * a 120 Hz screen shows in step (NTSC's 1000/1001).
 */
constexpr double kMultipleSlack = 0.01;

bool isRealRate(double fps) { return fps >= 1 && fps <= kMaxVideoFps; }

}  // namespace

qint64 frameBudgetNs(double refresh_hz) {
  const double hz = refresh_hz > 0 ? refresh_hz : kUnknownRefreshHz;
  return static_cast<qint64>(kNsPerSecond / hz);
}

int refreshesPerFrame(double refresh_hz, double fps) {
  // NaN fails every comparison: not a real rate.
  if (!isRealRate(fps) || !(refresh_hz > 0)) return 0;
  const double times = refresh_hz / fps;
  const double whole = std::round(times);
  if (whole < 1 || std::abs(times - whole) > kMultipleSlack) return 0;
  return static_cast<int>(whole);
}

double refreshRateFor(double fps, const QList<double>& rates) {
  double best = 0;
  for (const double rate : rates) {
    if (refreshesPerFrame(rate, fps) > 0) best = std::max(best, rate);
  }
  return best;
}

double screenRateFor(double video_fps, bool video_alone, double preview_fps,
                     const QList<double>& rates) {
  if (isRealRate(preview_fps)) return refreshRateFor(preview_fps, rates);
  return video_alone ? refreshRateFor(video_fps, rates) : 0;
}

bool cropsToFill(double video_aspect, double screen_aspect, FillMode mode) {
  switch (mode) {
    case FillMode::kWhole:
      return false;
    case FillMode::kAlways:
      return video_aspect > 0 && screen_aspect > 0;
    case FillMode::kNearShape:
      break;
  }
  return cropsToFill(video_aspect, screen_aspect);
}

bool cropsToFill(double video_aspect, double screen_aspect) {
  constexpr double kMostCropped = 1.12;  // 12 % off the longer way.
  if (!(video_aspect > 0) || !(screen_aspect > 0)) return false;
  const double ratio = std::max(video_aspect, screen_aspect) /
                       std::min(video_aspect, screen_aspect);
  return ratio <= kMostCropped;
}

}  // namespace owl::media::playback::framepacing
