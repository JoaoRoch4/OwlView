// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/av.hpp), adapted for the app.

#pragma once

#include <memory>
#include <string>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/frame.h>
}

namespace vreduce {

struct PacketFree {
  void operator()(AVPacket* p) const { av_packet_free(&p); }
};
struct FrameFree {
  void operator()(AVFrame* f) const { av_frame_free(&f); }
};
struct CodecFree {
  void operator()(AVCodecContext* c) const { avcodec_free_context(&c); }
};

using Packet = std::unique_ptr<AVPacket, PacketFree>;
using Frame = std::unique_ptr<AVFrame, FrameFree>;
using CodecContext = std::unique_ptr<AVCodecContext, CodecFree>;

Packet make_packet();
Frame make_frame();

/** FFmpeg's text for an AVERROR code. */
std::string av_error_text(int err);

}  // namespace vreduce
