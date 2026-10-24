// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/audio.cpp).

#include "audio.hpp"

#include <algorithm>

namespace vreduce {

namespace {

Error audio_error(const char* what, int err) {
  return Error{Stage::mux, std::string(what) + ": " + av_error_text(err)};
}

}  // namespace

bool mp4_carries(AVCodecID id) {
  return id == AV_CODEC_ID_AAC || id == AV_CODEC_ID_MP3 ||
         id == AV_CODEC_ID_OPUS || id == AV_CODEC_ID_FLAC;
}

std::expected<AudioTranscoder, Error> AudioTranscoder::open(
    const AVCodecParameters* in, AVRational in_tb) {
  AudioTranscoder t;
  t.in_tb_ = in_tb;
  const AVCodec* dec = avcodec_find_decoder(in->codec_id);
  const AVCodec* enc = avcodec_find_encoder(AV_CODEC_ID_AAC);
  if (!dec || !enc) {
    return std::unexpected(
        Error{Stage::mux, "no audio decoder or AAC encoder"});
  }
  t.dec_.reset(avcodec_alloc_context3(dec));
  int r = avcodec_parameters_to_context(t.dec_.get(), in);
  if (r >= 0) r = avcodec_open2(t.dec_.get(), dec, nullptr);
  if (r < 0) return std::unexpected(audio_error("audio decoder", r));
  if (t.dec_->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC) {
    av_channel_layout_default(&t.dec_->ch_layout,
                              t.dec_->ch_layout.nb_channels);
  }

  t.enc_.reset(avcodec_alloc_context3(enc));
  AVCodecContext* e = t.enc_.get();
  e->sample_fmt = AV_SAMPLE_FMT_FLTP;
  e->sample_rate = t.dec_->sample_rate;
  av_channel_layout_copy(&e->ch_layout, &t.dec_->ch_layout);
  e->bit_rate = 160'000;
  e->time_base = {1, e->sample_rate};
  e->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;  // MP4 keeps the AudioSpecificConfig
                                            // in the header
  r = avcodec_open2(e, enc, nullptr);
  if (r < 0) return std::unexpected(audio_error("AAC encoder", r));

  SwrContext* swr = nullptr;
  r = swr_alloc_set_opts2(&swr, &e->ch_layout, e->sample_fmt, e->sample_rate,
                          &t.dec_->ch_layout, t.dec_->sample_fmt,
                          t.dec_->sample_rate, 0, nullptr);
  t.swr_.reset(swr);
  if (r >= 0) r = swr_init(swr);
  if (r < 0) return std::unexpected(audio_error("resampler", r));
  t.fifo_.reset(av_audio_fifo_alloc(e->sample_fmt, e->ch_layout.nb_channels,
                                    e->frame_size));
  t.par_.reset(avcodec_parameters_alloc());
  avcodec_parameters_from_context(t.par_.get(), e);
  return t;
}

AVRational AudioTranscoder::out_time_base() const { return enc_->time_base; }

std::expected<void, Error> AudioTranscoder::receive_packets(
    std::vector<Packet>& out) {
  for (;;) {
    Packet p = make_packet();
    const int r = avcodec_receive_packet(enc_.get(), p.get());
    if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) return {};
    if (r < 0) return std::unexpected(audio_error("AAC encoding", r));
    out.push_back(std::move(p));
  }
}

// Encodes whole frames from the FIFO; with flush, the last partial one too.
std::expected<void, Error> AudioTranscoder::encode_fifo(
    bool flush, std::vector<Packet>& out) {
  const int frame_size = enc_->frame_size;
  while (av_audio_fifo_size(fifo_.get()) >= frame_size ||
         (flush && av_audio_fifo_size(fifo_.get()) > 0)) {
    const int n = std::min(frame_size, av_audio_fifo_size(fifo_.get()));
    Frame f = make_frame();
    f->nb_samples = n;
    f->format = enc_->sample_fmt;
    f->sample_rate = enc_->sample_rate;
    av_channel_layout_copy(&f->ch_layout, &enc_->ch_layout);
    if (int r = av_frame_get_buffer(f.get(), 0); r < 0) {
      return std::unexpected(audio_error("audio frame", r));
    }
    // FFmpeg's FIFO takes the planes as void**.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    av_audio_fifo_read(fifo_.get(), reinterpret_cast<void**>(f->data), n);
    f->pts = next_pts_;
    next_pts_ += n;
    if (int r = avcodec_send_frame(enc_.get(), f.get()); r < 0) {
      return std::unexpected(audio_error("AAC encoding", r));
    }
    if (auto r = receive_packets(out); !r) return r;
  }
  return {};
}

std::expected<std::vector<Packet>, Error> AudioTranscoder::push(
    const AVPacket* pkt) {
  std::vector<Packet> out;
  int r = avcodec_send_packet(dec_.get(), pkt);
  if (r < 0 && r != AVERROR_EOF && r != AVERROR_INVALIDDATA) {
    return std::unexpected(audio_error("audio decoding", r));
  }
  for (;;) {
    Frame in = make_frame();
    r = avcodec_receive_frame(dec_.get(), in.get());
    if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) break;
    if (r < 0) return std::unexpected(audio_error("audio decoding", r));
    if (next_pts_ ==
        AV_NOPTS_VALUE) {  // the first sample's time, on the source's timeline
      next_pts_ = in->best_effort_timestamp == AV_NOPTS_VALUE
                      ? 0
                      : av_rescale_q(in->best_effort_timestamp, in_tb_,
                                     enc_->time_base);
    }
    Frame conv = make_frame();
    conv->format = enc_->sample_fmt;
    conv->sample_rate = enc_->sample_rate;
    av_channel_layout_copy(&conv->ch_layout, &enc_->ch_layout);
    r = swr_convert_frame(swr_.get(), conv.get(), in.get());
    if (r < 0) return std::unexpected(audio_error("resampling", r));
    // FFmpeg's FIFO takes the planes as void**.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    av_audio_fifo_write(fifo_.get(), reinterpret_cast<void**>(conv->data),
                        conv->nb_samples);
    if (auto e = encode_fifo(false, out); !e) return std::unexpected(e.error());
  }
  if (!pkt) {  // flush: the rest of the FIFO, then the encoder
    if (auto e = encode_fifo(true, out); !e) return std::unexpected(e.error());
    avcodec_send_frame(enc_.get(), nullptr);
    if (auto e = receive_packets(out); !e) return std::unexpected(e.error());
  }
  return out;
}

}  // namespace vreduce
