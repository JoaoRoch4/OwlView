// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/audio.hpp).

#pragma once

#include <cstdint>
#include <expected>
#include <memory>
#include <vector>

#include "av.hpp"
#include "progress.hpp"

extern "C" {
#include <libavutil/audio_fifo.h>
#include <libswresample/swresample.h>
}

namespace vreduce {

/**
 * Whether the audio is copied as is: codecs every player takes inside MP4
 * (AAC, MP3, Opus, FLAC). FFmpeg's MP4 muxer accepts more, Vorbis included,
 * but Android's own players and Firefox would not play it.
 */
bool mp4_carries(AVCodecID id);

/**
 * Audio MP4 cannot carry (Vorbis, for one) re-encoded as AAC at 160 kb/s,
 * keeping the sample rate and channel layout.
 */
class AudioTranscoder {
 public:
  static std::expected<AudioTranscoder, Error> open(const AVCodecParameters* in,
                                                    AVRational in_tb);

  const AVCodecParameters* out_params() const { return par_.get(); }
  AVRational out_time_base() const;

  /**
   * One input packet in, the AAC packets it completes out (in out_time_base).
   * nullptr flushes everything left.
   */
  std::expected<std::vector<Packet>, Error> push(const AVPacket* pkt);

 private:
  struct SwrFree {
    void operator()(SwrContext* s) const { swr_free(&s); }
  };
  struct FifoFree {
    void operator()(AVAudioFifo* f) const { av_audio_fifo_free(f); }
  };
  struct ParFree {
    void operator()(AVCodecParameters* p) const { avcodec_parameters_free(&p); }
  };
  std::expected<void, Error> encode_fifo(bool flush, std::vector<Packet>& out);
  std::expected<void, Error> receive_packets(std::vector<Packet>& out);

  CodecContext dec_, enc_;
  std::unique_ptr<SwrContext, SwrFree> swr_;
  std::unique_ptr<AVAudioFifo, FifoFree> fifo_;
  std::unique_ptr<AVCodecParameters, ParFree> par_;
  AVRational in_tb_{};
  std::int64_t next_pts_ = AV_NOPTS_VALUE;  // in samples
};

}  // namespace vreduce
