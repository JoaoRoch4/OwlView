// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/decode.cpp), adapted for the app.

#include "decode.hpp"

namespace vreduce {

namespace {

Error decode_error(int err) { return Error{Stage::decode, av_error_text(err)}; }

}  // namespace

std::expected<Decoder, Error> Decoder::open(const AVCodecParameters* par,
                                            int threads) {
  const AVCodec* codec = avcodec_find_decoder(par->codec_id);
  if (!codec) {
    return std::unexpected(Error{
        Stage::decode,
        "no decoder for " + std::string(avcodec_get_name(par->codec_id))});
  }
  Decoder d;
  d.ctx_.reset(avcodec_alloc_context3(codec));
  int r = avcodec_parameters_to_context(d.ctx_.get(), par);
  if (r < 0) return std::unexpected(decode_error(r));
  d.ctx_->thread_count = threads;
  d.ctx_->thread_type = FF_THREAD_FRAME;
  r = avcodec_open2(d.ctx_.get(), codec, nullptr);
  if (r < 0) return std::unexpected(decode_error(r));
  return d;
}

std::expected<std::vector<Frame>, Error> Decoder::decode(const AVPacket* pkt) {
  std::vector<Frame> out;
  auto receive = [&]() -> int {
    for (;;) {
      Frame f = make_frame();
      const int r = avcodec_receive_frame(ctx_.get(), f.get());
      if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) return 0;
      if (r < 0) return r;
      out.push_back(std::move(f));
    }
  };
  int r = avcodec_send_packet(ctx_.get(), pkt);
  if (r == AVERROR(EAGAIN)) {  // output must be taken first
    r = receive();
    if (r < 0) return std::unexpected(decode_error(r));
    r = avcodec_send_packet(ctx_.get(), pkt);
  }
  // A corrupt packet is skipped: the decoder conceals it, the job goes on.
  if (r < 0 && r != AVERROR_EOF && r != AVERROR_INVALIDDATA) {
    return std::unexpected(decode_error(r));
  }
  r = receive();
  if (r < 0 && r != AVERROR_INVALIDDATA) {
    return std::unexpected(decode_error(r));
  }
  return out;
}

}  // namespace vreduce
