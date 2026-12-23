// SPDX-License-Identifier: BSD-3-Clause

#include "soundboost.h"

#include <QtGlobal>

#ifdef Q_OS_ANDROID
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

extern "C" {
#include <libswresample/swresample.h>
}

#include "applogcalls.h"
#include "boostlimiter.h"
#endif

namespace owl::media::playback {

namespace {

#ifdef Q_OS_ANDROID

/** What every sound playing reads, on FFmpeg's threads. */
std::atomic<float> gain = 1;

/** One converter's sound: a video, until its end or a seek. */
struct Voice {
  BoostLimiter limiter;
  AVSampleFormat format;
  std::size_t channels;
};

template <typename Sample>
void boost(Voice& voice, uint8_t* out, int frames) {
  // FFmpeg gives the samples as bytes.
  voice.limiter.process(
      std::span(std::bit_cast<Sample*>(out),
                static_cast<std::size_t>(frames) * voice.channels));
}

void* openVoice(AVSampleFormat in, AVSampleFormat out, int channels,
                int sample_rate) {
  // At another speed Qt converts twice, around its pitch correction: the
  // second time from interleaved floats, boosted already. Decoders give
  // floats a channel at a time (but for a WAV of floats, left as it is).
  if (in == AV_SAMPLE_FMT_FLT) return nullptr;
  if (out != AV_SAMPLE_FMT_FLT && out != AV_SAMPLE_FMT_S16 &&
      out != AV_SAMPLE_FMT_S32) {
    return nullptr;
  }
  return std::make_unique<Voice>(BoostLimiter(channels, sample_rate), out,
                                 static_cast<std::size_t>(channels))
      .release();  // FFmpeg's, until closeVoice().
}

void processVoice(void* state, uint8_t* const* out, int frames) {
  Voice& voice = *static_cast<Voice*>(state);
  voice.limiter.setGain(gain.load(std::memory_order_relaxed));
  if (voice.format == AV_SAMPLE_FMT_FLT) {
    boost<float>(voice, out[0], frames);
  } else if (voice.format == AV_SAMPLE_FMT_S16) {
    boost<std::int16_t>(voice, out[0], frames);
  } else {
    boost<std::int32_t>(voice, out[0], frames);
  }
}

void closeVoice(void* state) {
  const std::unique_ptr<Voice> voice(static_cast<Voice*>(state));
}

constexpr SwrOutputTap kTap = {openVoice, processVoice, closeVoice};

#endif

}  // namespace

void applySoundBoost(double decibels) {
#ifdef Q_OS_ANDROID
  gain = static_cast<float>(std::pow(10.0, decibels / 20));
  swr_set_output_tap(&kTap);
  owl::core::applog::info(owl::core::applog::kMedia, "sound: {} dB louder",
                          decibels);
#else
  Q_UNUSED(decibels);
#endif
}

}  // namespace owl::media::playback
