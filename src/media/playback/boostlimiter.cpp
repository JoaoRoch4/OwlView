// SPDX-License-Identifier: BSD-3-Clause

#include "boostlimiter.h"

#include <algorithm>
#include <cmath>
#include <concepts>
#include <limits>

namespace owl::media::playback {

namespace {

constexpr float kGainMs = 20;
constexpr float kReleaseMs = 150;

/** The step a frame that gets most of the way there in ms. */
float stepFor(float ms, int sample_rate) {
  return 1 - std::exp(-1000 / (ms * static_cast<float>(sample_rate)));
}

/** Full scale of an integer sample: 32768 for 16 bits. */
template <std::integral Sample>
constexpr double kScale =
    static_cast<double>(std::numeric_limits<Sample>::max()) + 1;

float read(float sample) { return std::isfinite(sample) ? sample : 0; }

template <std::integral Sample>
float read(Sample sample) {
  return static_cast<float>(sample / kScale<Sample>);
}

void write(float value, float& sample) { sample = value; }

template <std::integral Sample>
void write(float value, Sample& sample) {
  using Limits = std::numeric_limits<Sample>;
  sample = static_cast<Sample>(std::clamp(std::round(value * kScale<Sample>),
                                          static_cast<double>(Limits::min()),
                                          static_cast<double>(Limits::max())));
}

}  // namespace

BoostLimiter::BoostLimiter(int channels, int sample_rate)
    : channels_(static_cast<std::size_t>(std::max(channels, 1))),
      window_(static_cast<std::size_t>(
          std::max(sample_rate * kLookAheadMs / 1000, 1))),
      smooth_(stepFor(kGainMs, std::max(sample_rate, 1))),
      release_(stepFor(kReleaseMs, std::max(sample_rate, 1))),
      frame_(channels_),
      late_(window_ * channels_),
      downs_(window_, 1.0F),
      sum_(static_cast<double>(window_)) {}

void BoostLimiter::process(std::span<float> samples) { run(samples); }
void BoostLimiter::process(std::span<std::int16_t> samples) { run(samples); }
void BoostLimiter::process(std::span<std::int32_t> samples) { run(samples); }

template <typename Sample>
void BoostLimiter::run(std::span<Sample> samples) {
  boosting_ = boosting_ || target_ > 1;
  if (!boosting_) return;
  for (std::size_t at = 0; at + channels_ <= samples.size(); at += channels_) {
    const std::span<Sample> frame = samples.subspan(at, channels_);
    std::ranges::transform(frame, frame_.begin(),
                           [](Sample sample) { return read(sample); });
    step();
    for (std::size_t c = 0; c < channels_; ++c) write(frame_[c], frame[c]);
  }
}

void BoostLimiter::step() {
  gain_ += (target_ - gain_) * smooth_;
  float peak = 0;
  for (float& sample : frame_) {
    sample *= gain_;
    peak = std::max(peak, std::abs(sample));
  }
  std::ranges::copy(
      frame_, late_.begin() + static_cast<std::ptrdiff_t>(at_ * channels_));
  const float down = turnDown(peak);
  at_ = (at_ + 1) % window_;
  // The oldest one, which comes out now, is where the next will be written.
  for (std::size_t c = 0; c < channels_; ++c) {
    // The average is exact to a rounding; the clamp is for that rounding.
    frame_[c] =
        std::clamp(late_[at_ * channels_ + c] * down, -kCeiling, kCeiling);
  }
}

float BoostLimiter::turnDown(float peak) {
  const float wanted = peak > kCeiling ? kCeiling / peak : 1;
  while (!dips_.empty() && dips_.back().gain >= wanted) dips_.pop_back();
  dips_.push_back({now_, wanted});
  if (dips_.front().frame + static_cast<std::int64_t>(window_) <= now_) {
    dips_.pop_front();
  }
  ++now_;
  // Down at once, up slowly; the average over the window below makes "at
  // once" a slope that ends as the peak comes out.
  held_ = std::min(dips_.front().gain, held_ + (1 - held_) * release_);
  sum_ += static_cast<double>(held_) - static_cast<double>(downs_[at_]);
  downs_[at_] = held_;
  return static_cast<float>(sum_ / static_cast<double>(window_));
}

}  // namespace owl::media::playback
