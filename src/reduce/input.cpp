// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/input.cpp), adapted for the app.

#include "input.hpp"

#include <cstdio>

extern "C" {
#include <libavutil/mem.h>
}

namespace vreduce {

namespace {

constexpr int kBufferSize = 256 * 1024;

Error input_error(int err) { return Error{Stage::input, av_error_text(err)}; }

double valid_rate(AVRational r) {
  return r.num > 0 && r.den > 0 ? av_q2d(r) : 0;
}

int interrupted(void* opaque) {
  return static_cast<std::stop_token*>(opaque)->stop_requested();
}

int read_packet(void* opaque, std::uint8_t* data, int size) {
  const int n = static_cast<Reader*>(opaque)->read(data, size);
  return n == 0 ? AVERROR_EOF : n < 0 ? AVERROR(EIO) : n;
}

std::int64_t seek(void* opaque, std::int64_t offset, int whence) {
  auto* reader = static_cast<Reader*>(opaque);
  if (whence & AVSEEK_SIZE) return reader->size();
  return reader->seek(offset, whence & ~AVSEEK_FORCE);
}

}  // namespace

void Input::FreeIo::operator()(AVIOContext* io) const {
  // FFmpeg may have replaced the one given
  av_freep(static_cast<void*>(&io->buffer));
  avio_context_free(&io);
}

std::expected<Input, Error> Input::open(std::unique_ptr<Reader> reader,
                                        const std::string& name,
                                        std::stop_token stop) {
  Input in;
  in.reader_ = std::move(reader);
  in.stop_ = std::make_unique<std::stop_token>(std::move(stop));
  auto* buffer = static_cast<std::uint8_t*>(av_malloc(kBufferSize));
  in.io_.reset(avio_alloc_context(buffer, kBufferSize, 0, in.reader_.get(),
                                  read_packet, nullptr, seek));
  if (!in.io_) {
    av_free(buffer);
    return std::unexpected(Error{Stage::input, "out of memory"});
  }
  AVFormatContext* raw = avformat_alloc_context();
  raw->pb = in.io_.get();
  raw->flags |= AVFMT_FLAG_CUSTOM_IO;
  raw->interrupt_callback = {interrupted, in.stop_.get()};
  int r = avformat_open_input(&raw, name.c_str(), nullptr,
                              nullptr);  // frees raw on failure
  if (r < 0) return std::unexpected(input_error(r));
  in.fmt_.reset(raw);
  r = avformat_find_stream_info(raw, nullptr);
  if (r < 0) return std::unexpected(input_error(r));
  in.video_ = av_find_best_stream(raw, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
  if (in.video_ < 0) {
    return std::unexpected(Error{Stage::input, "no video stream"});
  }
  in.audio_ =
      av_find_best_stream(raw, AVMEDIA_TYPE_AUDIO, -1, in.video_, nullptr, 0);
  if (in.audio_ < 0) in.audio_ = -1;

  const AVStream* st = raw->streams[in.video_];
  in.info_.w = st->codecpar->width;
  in.info_.h = st->codecpar->height;
  in.info_.codec = avcodec_get_name(st->codecpar->codec_id);
  in.info_.interlaced = st->codecpar->field_order != AV_FIELD_UNKNOWN &&
                        st->codecpar->field_order != AV_FIELD_PROGRESSIVE;
  if (st->duration != AV_NOPTS_VALUE) {
    in.info_.dur = static_cast<double>(st->duration) * av_q2d(st->time_base);
  } else if (raw->duration != AV_NOPTS_VALUE) {
    in.info_.dur = static_cast<double>(raw->duration) / AV_TIME_BASE;
  }
  // The average rate: frames over duration when both are known.
  if (st->nb_frames > 0 && in.info_.dur > 0) {
    in.info_.fps = static_cast<double>(st->nb_frames) / in.info_.dur;
  } else if (const double avg = valid_rate(st->avg_frame_rate); avg > 0) {
    in.info_.fps = avg;
  } else {
    in.info_.fps = valid_rate(st->r_frame_rate);
  }
  return in;
}

const AVCodecParameters* Input::video_params() const {
  return fmt_->streams[video_]->codecpar;
}

AVRational Input::video_time_base() const {
  return fmt_->streams[video_]->time_base;
}

const AVCodecParameters* Input::audio_params() const {
  return audio_ < 0 ? nullptr : fmt_->streams[audio_]->codecpar;
}

AVRational Input::audio_time_base() const {
  return audio_ < 0 ? AVRational{0, 1} : fmt_->streams[audio_]->time_base;
}

std::expected<std::optional<Demuxed>, Error> Input::read() {
  Packet p = make_packet();
  for (;;) {
    const int r = av_read_frame(fmt_.get(), p.get());
    if (r == AVERROR_EOF) return std::optional<Demuxed>{};
    if (r < 0) return std::unexpected(input_error(r));
    if (p->stream_index == video_ || p->stream_index == audio_) {
      const bool video = p->stream_index == video_;
      return std::optional<Demuxed>{Demuxed{std::move(p), video}};
    }
    av_packet_unref(p.get());
  }
}

}  // namespace vreduce
