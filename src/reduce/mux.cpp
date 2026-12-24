// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/mux.cpp), adapted for the app.

#include "mux.hpp"

#include <cmath>
#include <cstring>
#include <utility>

extern "C" {
#include <libavutil/mem.h>
}

namespace vreduce {

namespace {

Error mux_error(const char* what, int err) {
  return Error{Stage::mux, std::string(what) + ": " + av_error_text(err)};
}

constexpr AVRational us = {1, 1'000'000};

}  // namespace

std::expected<Muxer, Error> Muxer::open(const std::string& path, int w, int h,
                                        double fps, bool full_range,
                                        const AVCodecParameters* video_in,
                                        const AVCodecParameters* audio,
                                        AVRational audio_tb) {
  Muxer m;
  m.fps_ = fps > 0 ? fps : 30;
  int r = avformat_alloc_output_context2(&m.oc_, nullptr, "mp4", path.c_str());
  if (r < 0) return std::unexpected(mux_error("output", r));

  m.video_ = avformat_new_stream(m.oc_, nullptr);
  m.video_->time_base = {1, 90'000};
  AVCodecParameters* vp = m.video_->codecpar;
  vp->codec_type = AVMEDIA_TYPE_VIDEO;
  vp->codec_id = AV_CODEC_ID_H264;
  vp->width = w;
  vp->height = h;
  vp->color_range = full_range ? AVCOL_RANGE_JPEG : AVCOL_RANGE_MPEG;
  vp->color_primaries = AVCOL_PRI_BT709;
  vp->color_trc = AVCOL_TRC_BT709;
  vp->color_space = AVCOL_SPC_BT709;
  // The frames keep the source's coded orientation (libavcodec doesn't turn
  // them), so its display matrix still applies: MP4 writes it in the track
  // header.
  if (const AVPacketSideData* matrix = av_packet_side_data_get(
          video_in->coded_side_data, video_in->nb_coded_side_data,
          AV_PKT_DATA_DISPLAYMATRIX)) {
    if (AVPacketSideData* copy = av_packet_side_data_new(
            &vp->coded_side_data, &vp->nb_coded_side_data,
            AV_PKT_DATA_DISPLAYMATRIX, matrix->size, 0)) {
      std::memcpy(copy->data, matrix->data, matrix->size);
    }
  }

  if (audio) {
    m.audio_in_tb_ = audio_tb;
    m.audio_ = avformat_new_stream(m.oc_, nullptr);
    if (mp4_carries(audio->codec_id)) {
      avcodec_parameters_copy(m.audio_->codecpar, audio);
      m.audio_->codecpar->codec_tag = 0;
      m.audio_->time_base = audio_tb;
    } else {
      auto t = AudioTranscoder::open(audio, audio_tb);
      if (!t) return std::unexpected(t.error());
      m.transcoder_ = std::move(*t);
      avcodec_parameters_copy(m.audio_->codecpar, m.transcoder_->out_params());
      m.audio_->time_base = m.transcoder_->out_time_base();
    }
  }

  r = avio_open(&m.oc_->pb, path.c_str(), AVIO_FLAG_WRITE);
  if (r < 0) {
    return std::unexpected(mux_error("cannot write the output file", r));
  }
  return m;
}

Muxer::Muxer(Muxer&& o) noexcept
    : oc_(std::exchange(o.oc_, nullptr)),
      video_(o.video_),
      audio_(o.audio_),
      audio_in_tb_(o.audio_in_tb_),
      transcoder_(std::move(o.transcoder_)),
      fps_(o.fps_),
      audio_offset_s_(o.audio_offset_s_),
      header_(o.header_),
      finished_(o.finished_),
      pending_audio_(std::move(o.pending_audio_)) {}

Muxer::~Muxer() {
  if (!oc_) return;
  if (oc_->pb) avio_closep(&oc_->pb);
  avformat_free_context(oc_);
}

std::expected<void, Error> Muxer::write_header(
    std::span<const std::uint8_t> extradata) {
  AVCodecParameters* vp = video_->codecpar;
  vp->extradata = static_cast<std::uint8_t*>(
      av_mallocz(extradata.size() + AV_INPUT_BUFFER_PADDING_SIZE));
  std::memcpy(vp->extradata, extradata.data(), extradata.size());
  vp->extradata_size = static_cast<int>(extradata.size());
  // A later audio start stays in an edit list (the MP4 muxer's default).
  const int r = avformat_write_header(oc_, nullptr);
  if (r < 0) return std::unexpected(mux_error("header", r));
  header_ = true;
  for (Pending& p :
       pending_audio_) {  // the header may have changed the time bases
    if (auto e = write_audio(*p.pkt, p.offset_s); !e) return e;
  }
  pending_audio_.clear();
  return {};
}

std::expected<void, Error> Muxer::write_video(
    const EncodedPacket& pkt, std::span<const std::uint8_t> extradata) {
  if (!header_) {
    if (auto e = write_header(extradata); !e) return e;
  }
  Packet p = make_packet();
  if (int r = av_new_packet(p.get(), static_cast<int>(pkt.data.size()));
      r < 0) {
    return std::unexpected(mux_error("packet", r));
  }
  std::memcpy(p->data, pkt.data.data(), pkt.data.size());
  p->stream_index = video_->index;
  p->pts = p->dts = av_rescale_q(pkt.pts_us, us, video_->time_base);
  p->duration = av_rescale_q(std::llround(1e6 / fps_), us, video_->time_base);
  if (pkt.key) p->flags |= AV_PKT_FLAG_KEY;
  if (int r = av_interleaved_write_frame(oc_, p.get()); r < 0) {
    return std::unexpected(mux_error("writing video", r));
  }
  return {};
}

std::expected<void, Error> Muxer::write_audio(const AVPacket& pkt,
                                              double offset_s) {
  if (!audio_) return {};
  if (!header_) {
    Packet copy(av_packet_clone(&pkt));
    pending_audio_.push_back({std::move(copy), offset_s});
    return {};
  }
  audio_offset_s_ = offset_s;
  if (transcoder_) {
    AudioTranscoder& t = *transcoder_;
    auto out = t.push(&pkt);
    if (!out) return std::unexpected(out.error());
    for (Packet& p : *out) {
      if (auto e = write_audio_out(std::move(p), t.out_time_base(), offset_s);
          !e) {
        return e;
      }
    }
    return {};
  }
  return write_audio_out(Packet(av_packet_clone(&pkt)), audio_in_tb_, offset_s);
}

/** Moves the packet onto the output's timeline (from `tb`, less the offset). */
std::expected<void, Error> Muxer::write_audio_out(Packet p, AVRational tb,
                                                  double offset_s) {
  const std::int64_t offset = std::llround(offset_s / av_q2d(tb));
  if (p->pts != AV_NOPTS_VALUE) p->pts -= offset;
  if (p->dts != AV_NOPTS_VALUE) p->dts -= offset;
  if (p->pts != AV_NOPTS_VALUE && p->pts < 0) {
    return {};  // before the first video frame
  }
  av_packet_rescale_ts(p.get(), tb, audio_->time_base);
  p->stream_index = audio_->index;
  if (int r = av_interleaved_write_frame(oc_, p.get()); r < 0) {
    return std::unexpected(mux_error("writing audio", r));
  }
  return {};
}

std::expected<void, Error> Muxer::finish() {
  if (finished_ || !oc_) return {};
  finished_ = true;
  if (!header_) {
    return std::unexpected(Error{Stage::mux, "no video was written"});
  }
  if (transcoder_) {
    AudioTranscoder& t = *transcoder_;
    auto out = t.push(nullptr);
    if (out) {
      for (Packet& p : *out) {
        if (auto e = write_audio_out(std::move(p), t.out_time_base(),
                                     audio_offset_s_);
            !e) {
          return e;
        }
      }
    }
  }
  if (int r = av_write_trailer(oc_); r < 0) {
    return std::unexpected(mux_error("trailer", r));
  }
  return {};
}

std::int64_t Muxer::bytes_written() const {
  return oc_ && oc_->pb ? avio_tell(oc_->pb) : 0;
}

}  // namespace vreduce
