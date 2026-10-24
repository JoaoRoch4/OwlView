// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/policy.cpp): the frame-rate cap.

#include "policy.hpp"

namespace vreduce {

FrameRateCap::FrameRateCap(double out_fps)
    : interval_(1 / out_fps), eps_(interval_ / 4) {}

bool FrameRateCap::keep(double t) {
  if (next_ && t < *next_ - eps_) return false;
  next_ = (next_ ? *next_ : t) + interval_;
  if (*next_ < t) {  // after a gap, count from this frame
    next_ = t + interval_;
  }
  return true;
}

}  // namespace vreduce
