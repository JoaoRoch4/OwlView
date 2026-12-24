// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/scale.cpp).

#include "scale.hpp"

extern "C" {
#include <libavutil/opt.h>
}

namespace vreduce {

namespace {

/** The deprecated full-range "J" formats, as their plain format. */
AVPixelFormat plain_format(AVPixelFormat f, bool& full) {
  switch (f) {
    case AV_PIX_FMT_YUVJ420P:
      full = true;
      return AV_PIX_FMT_YUV420P;
    case AV_PIX_FMT_YUVJ422P:
      full = true;
      return AV_PIX_FMT_YUV422P;
    case AV_PIX_FMT_YUVJ444P:
      full = true;
      return AV_PIX_FMT_YUV444P;
    case AV_PIX_FMT_YUVJ440P:
      full = true;
      return AV_PIX_FMT_YUV440P;
    default:
      return f;
  }
}

/**
 * swscale's coefficients for a source's matrix: as tagged, else BT.601
 * below 720 lines and BT.709 from there.
 */
int coefficients(AVColorSpace space, int height) {
  switch (space) {
    case AVCOL_SPC_BT2020_NCL:
    case AVCOL_SPC_BT2020_CL:
      return SWS_CS_BT2020;
    case AVCOL_SPC_BT709:
      return SWS_CS_ITU709;
    case AVCOL_SPC_SMPTE170M:
    case AVCOL_SPC_BT470BG:
      return SWS_CS_ITU601;
    default:
      return height >= 720 ? SWS_CS_ITU709 : SWS_CS_ITU601;
  }
}

}  // namespace

bool is_full_range(AVColorRange range, AVPixelFormat format) {
  bool full = range == AVCOL_RANGE_JPEG;
  plain_format(format, full);
  return full;
}

std::expected<Scaler, Error> Scaler::open(
    int src_w, int src_h, AVPixelFormat src_fmt, AVColorRange src_range,
    AVColorSpace src_space, int out_w, int out_h, int threads, bool full_out) {
  bool full = src_range == AVCOL_RANGE_JPEG;
  const AVPixelFormat fmt = plain_format(src_fmt, full);
  Scaler s;
  s.out_w_ = out_w;
  s.out_h_ = out_h;
  s.ctx_.reset(sws_alloc_context());
  SwsContext* c = s.ctx_.get();
  av_opt_set_int(c, "srcw", src_w, 0);
  av_opt_set_int(c, "srch", src_h, 0);
  av_opt_set_int(c, "src_format", fmt, 0);
  av_opt_set_int(c, "dstw", out_w, 0);
  av_opt_set_int(c, "dsth", out_h, 0);
  av_opt_set_int(c, "dst_format", AV_PIX_FMT_NV12, 0);
  av_opt_set_int(c, "sws_flags", SWS_BILINEAR, 0);
  av_opt_set_int(c, "threads", threads, 0);
  if (sws_init_context(c, nullptr, nullptr) < 0) {
    return std::unexpected(Error{Stage::scale, "cannot set up the scaler"});
  }
  // Output BT.709 in the range the encoder tags it with.
  const int src_cs = coefficients(src_space, src_h);
  sws_setColorspaceDetails(c, sws_getCoefficients(src_cs), full ? 1 : 0,
                           sws_getCoefficients(SWS_CS_ITU709), full_out ? 1 : 0,
                           0, 1 << 16, 1 << 16);
  return s;
}

std::expected<void, Error> Scaler::scale(const AVFrame& src, std::uint8_t* dst,
                                         std::size_t dst_size,
                                         Nv12Layout layout) {
  const std::size_t luma =
      static_cast<std::size_t>(layout.stride) * layout.slice_height;
  if (layout.stride < out_w_ || layout.slice_height < out_h_ ||
      dst_size < luma * 3 / 2) {
    return std::unexpected(
        Error{Stage::scale, "encoder buffer too small for the picture"});
  }
  // Only sws_scale_frame() splits a picture among the threads: sws_scale()
  // took "threads" and used one (measured 2026-12-23). It wants a frame that
  // owns its bytes: these stay the encoder's.
  Frame out = make_frame();
  out->width = out_w_;
  out->height = out_h_;
  out->format = AV_PIX_FMT_NV12;
  out->data[0] = dst;
  out->data[1] = dst + luma;
  out->linesize[0] = layout.stride;
  out->linesize[1] = layout.stride;
  out->buf[0] =
      av_buffer_create(dst, dst_size, [](void*, std::uint8_t*) {}, nullptr, 0);
  if (!out->buf[0]) {
    return std::unexpected(Error{Stage::scale, "no memory"});
  }
  if (const int r = sws_scale_frame(ctx_.get(), out.get(), &src); r < 0) {
    return std::unexpected(
        Error{Stage::scale, "scaling failed: " + av_error_text(r)});
  }
  return {};
}

}  // namespace vreduce
