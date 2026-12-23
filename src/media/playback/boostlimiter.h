// SPDX-License-Identifier: BSD-3-Clause

#ifndef BOOSTLIMITER_H
#define BOOSTLIMITER_H

#include <cstdint>
#include <deque>
#include <span>
#include <vector>

namespace owl::media::playback {

/**
 * Makes sound louder without ever clipping it (the user, 2026-12-23: "faz o
 * app amplificar um pouco o som", "não é para estourar também"): a gain,
 * and a peak limiter after it. What the gain would take over kCeiling is
 * turned down just enough, from kLookAheadMs before the peak, so there is
 * no step to hear, and back up slowly after it. Every channel turns down
 * together, which keeps the sound where it is between the ears.
 *
 * Seeing a peak before it comes delays the sound by the look-ahead. Until
 * the first gain above 1 the samples pass untouched, with no delay.
 */
class BoostLimiter {
 public:
  /** The loudest sample let out while boosting; full scale is 1. */
  static constexpr float kCeiling = 0.97F;
  static constexpr int kLookAheadMs = 5;

  BoostLimiter(int channels, int sample_rate);

  /** How many times louder, from 1; reached in some 20 ms, not at once. */
  void setGain(float gain) { target_ = gain; }

  /** Whole frames of interleaved samples, changed in place. */
  void process(std::span<float> samples);
  void process(std::span<std::int16_t> samples);
  void process(std::span<std::int32_t> samples);

  /** The delay of what passes, in frames, once boosting. */
  int delay() const { return static_cast<int>(window_) - 1; }

 private:
  /** The least gain asked for by a frame still in the window. */
  struct Dip {
    std::int64_t frame;
    float gain;
  };

  template <typename Sample>
  void run(std::span<Sample> samples);
  /** frame_ goes in, the one delay() before it comes out, in its place. */
  void step();
  /** How much to turn down now, for a frame whose loudest sample is peak. */
  float turnDown(float peak);

  std::size_t channels_;
  std::size_t window_; /**< The look-ahead, in frames. */
  float smooth_ = 0;   /**< How fast gain_ goes to target_, a frame. */
  float release_ = 0;  /**< How fast it turns back up, a frame. */
  float target_ = 1;
  float gain_ = 1;
  float held_ = 1; /**< The turn-down with its slow way back. */
  bool boosting_ = false;
  std::int64_t now_ = 0; /**< Frames seen. */
  std::vector<float> frame_;
  std::vector<float> late_;  /**< The last window_ frames, amplified. */
  std::vector<float> downs_; /**< held_ over them, for its average. */
  double sum_ = 0;           /**< Of downs_. */
  std::size_t at_ = 0;       /**< Where late_ and downs_ are written next. */
  /** The dips ahead, each smaller than the ones before it. */
  std::deque<Dip> dips_;
};

}  // namespace owl::media::playback

#endif  // BOOSTLIMITER_H
