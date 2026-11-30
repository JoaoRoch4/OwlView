// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/decode.hpp), adapted for the app
// (no deblocking skip: a local conversion is quality first).

#pragma once

#include <expected>
#include <vector>

#include "av.hpp"
#include "progress.hpp"

namespace vreduce {

/**
 * libavcodec with frame threads. Frames keep the packets' timestamps
 * (best_effort_timestamp, in the stream's time base).
 */
class Decoder {
 public:
  static std::expected<Decoder, Error> open(const AVCodecParameters* par,
                                            int threads = 4);

  /**
   * Sends one packet and returns the frames it produced. nullptr flushes the
   * decoder and returns what was left.
   */
  std::expected<std::vector<Frame>, Error> decode(const AVPacket* pkt);

 private:
  CodecContext ctx_;
};

}  // namespace vreduce
