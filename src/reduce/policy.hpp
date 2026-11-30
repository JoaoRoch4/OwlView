// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/policy.hpp): the frame-rate cap
// (the adaptive deblocking skip of its stream mode stays there).

#pragma once

#include <optional>

namespace vreduce {

/**
 * Thins frames that come faster than `out_fps`, by their timestamps. Frames
 * at or below that rate are all kept, bursts of variable frame rate included.
 */
class FrameRateCap {
 public:
  explicit FrameRateCap(double out_fps);
  bool keep(double t_seconds);

 private:
  double interval_, eps_;
  std::optional<double> next_;
};

}  // namespace vreduce
