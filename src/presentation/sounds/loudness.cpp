// SPDX-License-Identifier: BSD-3-Clause

#include "loudness.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

namespace owl::presentation::sounds {

namespace {

constexpr double kFullScale = 32768.0;

double amplitudeOf(double decibels) { return std::pow(10.0, decibels / 20.0); }

}  // namespace

double loudnessOf(const Pcm& pcm) {
  const std::size_t window =
      std::size_t{Pcm::kRate} * kLoudnessMs / 1000 * pcm.channels;
  // The squares of the window that ends at each sample, whole numbers so that
  // nothing is left over when it moves on.
  std::int64_t energy = 0;
  std::int64_t loudest = 0;
  for (std::size_t i = 0; i < pcm.samples.size(); ++i) {
    const std::int64_t in = pcm.samples[i];
    energy += in * in;
    if (i >= window) {
      const std::int64_t out = pcm.samples[i - window];
      energy -= out * out;
    }
    loudest = std::max(loudest, energy);
  }
  if (loudest == 0) return -HUGE_VAL;
  const double mean =
      static_cast<double>(loudest) / static_cast<double>(window);
  return 10.0 * std::log10(mean / (kFullScale * kFullScale));
}

void level(Pcm& pcm) {
  int peak = 0;
  for (const int sample : pcm.samples) peak = std::max(peak, std::abs(sample));
  if (peak == 0) return;
  const double gain = std::min(amplitudeOf(kLoudness - loudnessOf(pcm)),
                               amplitudeOf(kHighestPeak) * kFullScale / peak);
  for (std::int16_t& sample : pcm.samples)
    sample = static_cast<std::int16_t>(std::lround(sample * gain));
}

}  // namespace owl::presentation::sounds
