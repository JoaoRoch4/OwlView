// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/encode_mediacodec.cpp), adapted for
// the app.

#include "encode_mediacodec.hpp"

#include <media/NdkMediaFormat.h>

#include <cmath>

// MediaFormat keys are written as strings: Termux's libmediandk stub does not
// export the AMEDIAFORMAT_KEY_* constants (they are data symbols).

namespace vreduce {

namespace {

constexpr std::int64_t wait_us =
    10'000;  // each dequeue waits this long, then checks for stop
constexpr std::uint32_t flag_key_frame = 1;

Error encode_error(std::string what, int status = 0) {
  if (status != 0) what += " (" + std::to_string(status) + ")";
  return Error{Stage::encode, std::move(what)};
}

struct FormatFree {
  void operator()(AMediaFormat* f) const { AMediaFormat_delete(f); }
};
using Format = std::unique_ptr<AMediaFormat, FormatFree>;

}  // namespace

EncoderConfig default_encoder_config(bool full_range) {
  return {{
      {"bitrate-mode", 2},  // CBR: VBR ignores the target (spike 1)
      {"profile", 8},       // AVCProfileHigh
      {"level", 8192},      // AVCLevel42
      {"i-frame-interval", 2},
      {"max-bframes", 0},    // MediaCodec gives no DTS, so no reordering
      {"color-format", 21},  // COLOR_FormatYUV420SemiPlanar (NV12)
      {"color-range", full_range ? 1 : 2},  // COLOR_RANGE_FULL, _LIMITED
      {"color-standard", 1},                // BT.709
      {"color-transfer", 3},                // SDR video
  }};
}

std::expected<Encoder, Error> Encoder::open(const OutputPlan& plan,
                                            const EncoderConfig& config) {
  Encoder e;
  e.codec_.reset(AMediaCodec_createCodecByName("c2.qti.avc.encoder"));
  if (!e.codec_) {  // Another phone: its default H.264 encoder.
    e.codec_.reset(AMediaCodec_createEncoderByType("video/avc"));
  }
  if (!e.codec_) return std::unexpected(encode_error("no H.264 encoder"));
  Format fmt(AMediaFormat_new());
  AMediaFormat_setString(fmt.get(), "mime", "video/avc");
  AMediaFormat_setInt32(fmt.get(), "width", plan.w);
  AMediaFormat_setInt32(fmt.get(), "height", plan.h);
  AMediaFormat_setInt32(fmt.get(), "frame-rate",
                        static_cast<std::int32_t>(std::lround(plan.fps)));
  AMediaFormat_setInt32(fmt.get(), "bitrate", plan.bitrate);
  for (const auto& [key, value] : config.ints) {
    AMediaFormat_setInt32(fmt.get(), key.c_str(), value);
  }
  media_status_t s =
      AMediaCodec_configure(e.codec_.get(), fmt.get(), nullptr, nullptr,
                            AMEDIACODEC_CONFIGURE_FLAG_ENCODE);
  if (s != AMEDIA_OK) {
    return std::unexpected(encode_error("configure failed", s));
  }
  s = AMediaCodec_start(e.codec_.get());
  if (s != AMEDIA_OK) return std::unexpected(encode_error("start failed", s));
  e.layout_ = {plan.w, plan.h};
  if (Format in{AMediaCodec_getInputFormat(e.codec_.get())}) {
    std::int32_t v = 0;
    if (AMediaFormat_getInt32(in.get(), "stride", &v) && v > 0) {
      e.layout_.stride = v;
    }
    if (AMediaFormat_getInt32(in.get(), "slice-height", &v) && v > 0) {
      e.layout_.slice_height = v;
    }
  }
  e.frame_bytes_ = static_cast<std::size_t>(e.layout_.stride) *
                   e.layout_.slice_height * 3 / 2;
  return e;
}

std::expected<std::optional<Encoder::InputSlot>, Error> Encoder::acquire(
    const std::stop_token& st) {
  while (!st.stop_requested()) {
    const ssize_t idx = AMediaCodec_dequeueInputBuffer(codec_.get(), wait_us);
    if (idx == AMEDIACODEC_INFO_TRY_AGAIN_LATER) continue;
    if (idx < 0) {
      return std::unexpected(
          encode_error("dequeueInputBuffer failed", static_cast<int>(idx)));
    }
    std::size_t size = 0;
    std::uint8_t* data = AMediaCodec_getInputBuffer(codec_.get(), idx, &size);
    if (!data) return std::unexpected(encode_error("no input buffer"));
    return std::optional<InputSlot>{
        InputSlot{static_cast<std::size_t>(idx), data, size}};
  }
  return std::optional<InputSlot>{};
}

std::expected<void, Error> Encoder::submit(const InputSlot& slot,
                                           std::int64_t pts_us) {
  const media_status_t s =
      AMediaCodec_queueInputBuffer(codec_.get(), slot.index, 0, frame_bytes_,
                                   static_cast<std::uint64_t>(pts_us), 0);
  if (s != AMEDIA_OK) {
    return std::unexpected(encode_error("queueInputBuffer failed", s));
  }
  return {};
}

bool Encoder::request_key() {
  const Format key(AMediaFormat_new());
  AMediaFormat_setInt32(key.get(), "request-sync", 0);
  return AMediaCodec_setParameters(codec_.get(), key.get()) == AMEDIA_OK;
}

std::expected<void, Error> Encoder::finish_input(const std::stop_token& st) {
  // A free buffer only comes back while the drain thread empties the output:
  // once it has stopped (cancel or failure), waiting here would never end.
  while (!st.stop_requested()) {
    const ssize_t idx = AMediaCodec_dequeueInputBuffer(codec_.get(), wait_us);
    if (idx == AMEDIACODEC_INFO_TRY_AGAIN_LATER) continue;
    if (idx < 0) {
      return std::unexpected(
          encode_error("dequeueInputBuffer failed", static_cast<int>(idx)));
    }
    // idx >= 0 here: a buffer's index, which the NDK takes as size_t.
    const media_status_t s = AMediaCodec_queueInputBuffer(
        codec_.get(), static_cast<std::size_t>(idx), 0, 0, 0,
        AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
    if (s != AMEDIA_OK) {
      return std::unexpected(encode_error("queueing end of stream failed", s));
    }
    return {};
  }
  return {};  // Stopped: the caller has already given up on the output.
}

std::expected<std::optional<EncodedPacket>, Error> Encoder::next(
    const std::stop_token& st) {
  while (!ended_ && !st.stop_requested()) {
    AMediaCodecBufferInfo info{};
    const ssize_t idx =
        AMediaCodec_dequeueOutputBuffer(codec_.get(), &info, wait_us);
    if (idx == AMEDIACODEC_INFO_TRY_AGAIN_LATER ||
        idx == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED ||
        idx == AMEDIACODEC_INFO_OUTPUT_BUFFERS_CHANGED) {
      continue;
    }
    if (idx < 0) {
      return std::unexpected(
          encode_error("dequeueOutputBuffer failed", static_cast<int>(idx)));
    }
    std::size_t cap = 0;
    const std::uint8_t* buf =
        AMediaCodec_getOutputBuffer(codec_.get(), idx, &cap);
    std::optional<EncodedPacket> packet;
    if (buf && info.size > 0) {
      const std::uint8_t* begin = buf + info.offset;
      if (info.flags & AMEDIACODEC_BUFFER_FLAG_CODEC_CONFIG) {
        extradata_.assign(begin, begin + info.size);
      } else {
        packet = EncodedPacket{{begin, begin + info.size},
                               info.presentationTimeUs,
                               (info.flags & flag_key_frame) != 0};
      }
    }
    if (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) ended_ = true;
    AMediaCodec_releaseOutputBuffer(codec_.get(), idx, false);
    if (packet) return packet;
  }
  return std::optional<EncodedPacket>{};
}

}  // namespace vreduce
