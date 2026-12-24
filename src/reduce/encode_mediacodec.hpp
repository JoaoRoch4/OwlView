// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/encode_mediacodec.hpp), adapted for
// the app.

#pragma once

#include <media/NdkMediaCodec.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

#include "probe.hpp"
#include "progress.hpp"
#include "scale.hpp"

namespace vreduce {

/** MediaFormat integer keys on top of size, frame rate and bitrate. */
struct EncoderConfig {
  std::vector<std::pair<std::string, std::int32_t>> ints;
};

/**
 * Spike 1's configuration (docs/spikes/encoder-quality.md in VideoReducer):
 * CBR, High 4.2, a keyframe every 2 s, no B-frames, NV12 input, BT.709
 * output in the source's range.
 */
EncoderConfig default_encoder_config(bool full_range);

/** One encoded frame, Annex B, with its presentation time. */
struct EncodedPacket {
  std::vector<std::uint8_t> data;
  std::int64_t pts_us;
  bool key;
};

/**
 * c2.qti.avc.encoder (the SM6115's; else the phone's default H.264 encoder)
 * through AMediaCodec's synchronous API. The input side (acquire, submit,
 * finish_input) runs on one thread and the output side (next) on another,
 * which MediaCodec allows.
 */
class Encoder {
 public:
  struct InputSlot {
    std::size_t index;
    std::uint8_t* data;
    std::size_t size;
  };

  static std::expected<Encoder, Error> open(const OutputPlan& plan,
                                            const EncoderConfig& config);

  /** The input buffer's layout, as the component reports it. */
  Nv12Layout layout() const { return layout_; }

  /** A free input buffer; nullopt when stop is requested first. */
  std::expected<std::optional<InputSlot>, Error> acquire(
      const std::stop_token& st);
  std::expected<void, Error> submit(const InputSlot& slot, std::int64_t pts_us);
  /**
   * The next frame submitted is a keyframe: a scene starts with it. False
   * when the encoder doesn't take the request.
   */
  bool request_key();
  /** Marks the end of the input; returns early when stop is requested. */
  std::expected<void, Error> finish_input(const std::stop_token& st);

  /**
   * The next encoded frame; nullopt after the end of stream, or on stop.
   * Codec config buffers (SPS and PPS) are kept as extradata, not returned.
   */
  std::expected<std::optional<EncodedPacket>, Error> next(
      const std::stop_token& st);

  /** SPS and PPS in Annex B; valid once next() has returned a packet. */
  std::span<const std::uint8_t> extradata() const { return extradata_; }

 private:
  struct Free {
    void operator()(AMediaCodec* c) const {
      AMediaCodec_stop(c);
      AMediaCodec_delete(c);
    }
  };
  std::unique_ptr<AMediaCodec, Free> codec_;
  Nv12Layout layout_{};
  std::size_t frame_bytes_ = 0;
  std::vector<std::uint8_t> extradata_;
  bool ended_ = false;
};

}  // namespace vreduce
