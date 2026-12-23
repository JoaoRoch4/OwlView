// SPDX-License-Identifier: MIT

#include "scenecut.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>

extern "C" {
#include <libavutil/pixdesc.h>
}

namespace vreduce {

namespace {

/** How much of the whole range the grid changes, on average, at a cut. */
constexpr float kCut = 0.09F;
/** And how many times what it usually changes from frame to frame. */
constexpr float kTimes = 3;
/** How fast the usual change follows the frames: some ten of them. */
constexpr float kLearn = 0.1F;
/** Samples of a cell across and down: plenty for its mean. */
constexpr std::size_t kSamples = 8;

}  // namespace

std::optional<SceneCut::Grid> SceneCut::gridOf(const AVFrame& frame) {
  const AVPixFmtDescriptor* const format =
      av_pix_fmt_desc_get(static_cast<AVPixelFormat>(frame.format));
  if (!format || !frame.data[0] || frame.width < 1 || frame.height < 1 ||
      (format->flags & (AV_PIX_FMT_FLAG_RGB | AV_PIX_FMT_FLAG_HWACCEL |
                        AV_PIX_FMT_FLAG_BE)) != 0) {
    return std::nullopt;
  }
  const AVComponentDescriptor& luma = format->comp[0];
  const bool wide = luma.depth > 8;
  const auto most = static_cast<float>((1 << luma.depth) - 1);
  const auto sample = [&](std::size_t x, std::size_t y) {
    const std::uint8_t* const at =
        frame.data[luma.plane] +
        static_cast<std::ptrdiff_t>(y) * frame.linesize[luma.plane] +
        static_cast<std::ptrdiff_t>(x) * luma.step + luma.offset;
    if (!wide) return static_cast<float>(*at);
    std::uint16_t value = 0;
    std::memcpy(&value, at, sizeof(value));
    return static_cast<float>(value >> luma.shift);
  };
  const auto width = static_cast<std::size_t>(frame.width);
  const auto height = static_cast<std::size_t>(frame.height);
  constexpr std::size_t kAcross = kColumns * kSamples;
  constexpr std::size_t kDown = kRows * kSamples;
  Grid grid{};
  for (std::size_t row = 0; row < kDown; ++row) {
    const std::size_t y = (2 * row + 1) * height / (2 * kDown);
    for (std::size_t column = 0; column < kAcross; ++column) {
      const std::size_t x = (2 * column + 1) * width / (2 * kAcross);
      grid[row / kSamples * kColumns + column / kSamples] += sample(x, y);
    }
  }
  for (float& cell : grid) cell /= most * kSamples * kSamples;
  return grid;
}

bool SceneCut::starts(const AVFrame& frame, double t) {
  const std::optional<Grid> now = gridOf(frame);
  if (!now) return false;
  const std::optional<Grid> before = std::exchange(before_, now);
  if (!before) return false;
  float change = 0;
  for (std::size_t i = 0; i < now->size(); ++i) {
    change += std::abs((*now)[i] - (*before)[i]);
  }
  change /= static_cast<float>(now->size());
  // The first change has none to be compared with, and comes right after the
  // stream's own keyframe.
  const bool jump = usual_ && change > kCut && change > kTimes * *usual_;
  if (!jump) {
    usual_ = usual_ ? *usual_ + (change - *usual_) * kLearn : change;
    return false;
  }
  if (last_ && t - *last_ < kLeast) return false;
  last_ = t;
  return true;
}

}  // namespace vreduce
