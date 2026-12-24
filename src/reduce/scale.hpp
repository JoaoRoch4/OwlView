// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/scale.hpp).

#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>

#include "av.hpp"
#include "progress.hpp"

extern "C" {
#include <libswscale/swscale.h>
}

namespace vreduce {

/**
 * How an NV12 picture lies in the encoder's input buffer: rows of `stride`
 * bytes, the interleaved UV plane starting at stride x slice_height.
 */
struct Nv12Layout {
  int stride;
  int slice_height;
};

/**
 * Whether range and format say full range (PC, 0 to 255): a video with no
 * word of it is limited (TV, 16 to 235), as every player takes it.
 */
bool is_full_range(AVColorRange range, AVPixelFormat format);

/**
 * Bilinear scaling to BT.709 NV12, in full range or limited, written straight
 * into a buffer laid out as the encoder asks. The source's matrix comes from
 * its colorspace (by its height when unspecified); HDR transfers aren't tone
 * mapped. Each picture is split among `threads`.
 */
class Scaler {
 public:
  static std::expected<Scaler, Error> open(int src_w, int src_h,
                                           AVPixelFormat src_fmt,
                                           AVColorRange src_range,
                                           AVColorSpace src_space, int out_w,
                                           int out_h, int threads = 4,
                                           bool full_out = false);

  std::expected<void, Error> scale(const AVFrame& src, std::uint8_t* dst,
                                   std::size_t dst_size, Nv12Layout layout);

 private:
  struct Free {
    void operator()(SwsContext* c) const { sws_freeContext(c); }
  };
  std::unique_ptr<SwsContext, Free> ctx_;
  int out_w_ = 0, out_h_ = 0;
};

}  // namespace vreduce
