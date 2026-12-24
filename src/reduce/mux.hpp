// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/mux.hpp), adapted for the app.

#pragma once

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "audio.hpp"
#include "av.hpp"
#include "encode_mediacodec.hpp"
#include "progress.hpp"

namespace vreduce {

/**
 * A plain MP4, its index (moov) written at the end: a file to keep, which
 * every player and the gallery read whole. (VideoReducer writes a fragmented
 * one that plays while it grows; the app writes a .part file and renames it
 * once finished, so nothing reads it before.)
 */
class Muxer {
 public:
  /**
   * `video_in` is the source's video, whose rotation the copy keeps (a
   * phone's tall video is stored wide, with a display matrix turning it).
   * `audio` is nullptr when the source has none; otherwise it is copied when
   * MP4 carries the codec, or re-encoded as AAC.
   */
  static std::expected<Muxer, Error> open(const std::string& path, int w, int h,
                                          double fps, bool full_range,
                                          const AVCodecParameters* video_in,
                                          const AVCodecParameters* audio,
                                          AVRational audio_tb);

  Muxer(Muxer&&) noexcept;
  Muxer& operator=(Muxer&&) = delete;
  ~Muxer();

  /** The first call sets the stream's SPS/PPS and writes the header. */
  std::expected<void, Error> write_video(
      const EncodedPacket& pkt, std::span<const std::uint8_t> extradata);
  /**
   * `offset_s` (the first video frame's source time) is subtracted from the
   * audio's timestamps; audio from before it is dropped.
   */
  std::expected<void, Error> write_audio(const AVPacket& pkt, double offset_s);
  /** Flushes and writes the trailer (the index). Safe to call twice. */
  std::expected<void, Error> finish();

  std::int64_t bytes_written() const;

 private:
  Muxer() = default;
  std::expected<void, Error> write_header(
      std::span<const std::uint8_t> extradata);
  std::expected<void, Error> write_audio_out(Packet pkt, AVRational tb,
                                             double offset_s);

  AVFormatContext* oc_ = nullptr;
  AVStream *video_ = nullptr, *audio_ = nullptr;
  AVRational audio_in_tb_{};
  std::optional<AudioTranscoder> transcoder_;
  double fps_ = 30;
  double audio_offset_s_ =
      0;  // the last offset given, for the transcoder's flush
  bool header_ = false, finished_ = false;
  struct Pending {
    Packet pkt;
    double offset_s;
  };
  std::vector<Pending> pending_audio_;  // audio that came before the header
};

}  // namespace vreduce
