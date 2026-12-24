// SPDX-License-Identifier: BSD-3-Clause

#include "softframes.h"

#include <QFile>
#include <QTransform>
#include <algorithm>
#include <bit>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <span>
#include <utility>

#include "reduce/av.hpp"
#include "stillness.h"

extern "C" {
#include <libavutil/display.h>
#include <libswscale/swscale.h>
}

namespace owl::media::thumbs {

namespace {

/**
 * Packets read past the seek point before giving up on a frame (a stream
 * whose key frames are this far apart has no usable thumbnail anyway).
 */
constexpr int kMaxPackets = 600;
/** As FrameGrabber's own pictures. */
constexpr int kJpegQuality = 80;

struct InputClose {
  void operator()(AVFormatContext* format) const {
    avformat_close_input(&format);
  }
};
struct ScalerFree {
  void operator()(SwsContext* scaler) const { sws_freeContext(scaler); }
};
struct IoFree {
  void operator()(AVIOContext* io) const {
    av_freep(&io->buffer);
    avio_context_free(&io);
  }
};

}  // namespace

struct SoftFrames::State {
  std::unique_ptr<Reader> reader;
  qint64 at = 0; /**< Where reader reads next. */
  std::unique_ptr<AVIOContext, IoFree> io;
  std::unique_ptr<AVFormatContext, InputClose> format;
  vreduce::CodecContext decoder;
  std::unique_ptr<SwsContext, ScalerFree> scaler;
  int stream = -1;
  /** Clockwise degrees the picture turns to show (the display matrix). */
  double turn = 0;
  int scaling = SWS_BILINEAR;
  vreduce::Packet key; /**< findKey()'s, for decode(). */

  static int read(void* user, uint8_t* to, int most) {
    auto* state = static_cast<State*>(user);
    // FFmpeg's bytes as a file's.
    const qint64 got =
        state->reader->read(state->at, std::bit_cast<char*>(to), most);
    if (got == 0) return AVERROR_EOF;
    if (got < 0) return AVERROR(EIO);
    state->at += got;
    return static_cast<int>(got);
  }
  static int64_t seek(void* user, int64_t to, int whence) {
    auto* state = static_cast<State*>(user);
    if (whence == AVSEEK_SIZE) return state->reader->size();
    if (whence == SEEK_CUR) to += state->at;
    if (whence == SEEK_END) to += state->reader->size();
    state->at = to;
    return to;
  }
};

SoftFrames::SoftFrames(const QString& path, Care care) {
  open(path, nullptr, care);
}

SoftFrames::SoftFrames(std::unique_ptr<Reader> reader, Care care) {
  open(QString(), std::move(reader), care);
}

void SoftFrames::open(const QString& path, std::unique_ptr<Reader> reader,
                      Care care) {
  auto state = std::make_unique<State>();
  AVFormatContext* opened = nullptr;
  if (reader) {
    state->reader = std::move(reader);
    constexpr int kBuffer = 64 * 1024;
    // FFmpeg takes the buffer: it may make another in its place.
    auto* buffer = static_cast<unsigned char*>(av_malloc(kBuffer));
    state->io.reset(avio_alloc_context(buffer, kBuffer, 0, state.get(),
                                       State::read, nullptr, State::seek));
    opened = avformat_alloc_context();
    if (!state->io || !opened) return;
    opened->pb = state->io.get();
  }
  // It frees opened when it fails.
  if (avformat_open_input(&opened, path.toUtf8().constData(), nullptr,
                          nullptr) < 0) {
    return;
  }
  state->format.reset(opened);
  // An MP4's or a Matroska's head says all that a frame takes; the rest is
  // read for the rate and the like, a second or more of it from the web.
  const bool told =
      care == Care::kQuick &&
      std::ranges::any_of(std::span(opened->streams, opened->nb_streams),
                          [](const AVStream* stream) {
                            return stream->codecpar->codec_type ==
                                       AVMEDIA_TYPE_VIDEO &&
                                   stream->codecpar->width > 0 &&
                                   stream->codecpar->extradata_size > 0;
                          });
  if (!told && avformat_find_stream_info(opened, nullptr) < 0) return;
  const AVCodec* codec = nullptr;
  state->stream =
      av_find_best_stream(opened, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
  if (state->stream < 0 || codec == nullptr) return;
  const AVCodecParameters* parameters =
      opened->streams[state->stream]->codecpar;
  state->decoder.reset(avcodec_alloc_context3(codec));
  if (!state->decoder ||
      avcodec_parameters_to_context(state->decoder.get(), parameters) < 0) {
    return;
  }
  // Slice threads: frame threads would hold the first frame back until
  // several packets are in, and one frame is all a call wants.
  state->decoder->thread_count = care == Care::kWholeOneCore ? 1 : 4;
  state->decoder->thread_type = FF_THREAD_SLICE;
  if (care == Care::kQuick) {
    state->decoder->skip_loop_filter = AVDISCARD_ALL;
    state->decoder->flags2 |= AV_CODEC_FLAG2_FAST;
    state->scaling = SWS_FAST_BILINEAR;
  }
  if (avcodec_open2(state->decoder.get(), codec, nullptr) < 0) return;
  const AVPacketSideData* matrix = av_packet_side_data_get(
      parameters->coded_side_data, parameters->nb_coded_side_data,
      AV_PKT_DATA_DISPLAYMATRIX);
  if (matrix != nullptr &&
      matrix->size >= static_cast<size_t>(9 * sizeof(int32_t))) {
    // FFmpeg's matrix: int32_t[9].
    const auto* values = std::bit_cast<const int32_t*>(matrix->data);
    const double degrees = av_display_rotation_get(values);
    if (!std::isnan(degrees)) state->turn = -degrees;
  }
  state_ = std::move(state);
}

SoftFrames::~SoftFrames() = default;

bool SoftFrames::isAv1() const {
  return state_ && state_->decoder->codec_id == AV_CODEC_ID_AV1;
}

QImage SoftFrames::keyFrame(qint64 at_ms, QSize room) {
  return findKey(at_ms) < 0 ? QImage() : decode(room);
}

qint64 SoftFrames::findKey(qint64 at_ms) {
  if (!state_) return -1;
  State& s = *state_;
  s.key.reset();
  const AVStream* stream = s.format->streams[s.stream];
  const int64_t target =
      av_rescale_q(at_ms, AVRational{1, 1000}, stream->time_base);
  if (av_seek_frame(s.format.get(), s.stream, target, AVSEEK_FLAG_BACKWARD) <
      0) {
    return -1;
  }
  vreduce::Packet packet = vreduce::make_packet();
  for (int read = 0; read < kMaxPackets; ++read) {
    if (av_read_frame(s.format.get(), packet.get()) < 0) return -1;
    if (packet->stream_index == s.stream) {
      s.key = std::move(packet);
      const int64_t time =
          s.key->pts != AV_NOPTS_VALUE ? s.key->pts : s.key->dts;
      // Before 0 (an edit list) it is still a key frame, the first.
      return std::max<int64_t>(
          0, av_rescale_q(time, stream->time_base, AVRational{1, 1000}));
    }
    av_packet_unref(packet.get());
  }
  return -1;
}

std::optional<bool> SoftFrames::isStill(const std::atomic<bool>& gone) {
  if (!state_) return std::nullopt;
  State& s = *state_;
  const std::span streams(s.format->streams, s.format->nb_streams);
  // A song's cover, attached: no video at all.
  if ((streams[static_cast<size_t>(s.stream)]->disposition &
       AV_DISPOSITION_ATTACHED_PIC) != 0) {
    return std::nullopt;
  }
  // The sound isn't read: an MP4 jumps over it.
  for (AVStream* const stream : streams) {
    if (stream->index != s.stream) stream->discard = AVDISCARD_ALL;
  }
  owl::media::formats::Stillness stillness;
  const AVStream* video = streams[static_cast<size_t>(s.stream)];
  const vreduce::Packet packet = vreduce::make_packet();
  // A lone picture at the start of a long file of another kind (a Matroska)
  // is told long before the file's end.
  constexpr int64_t kFarthest = int64_t{32} * 1024 * 1024;
  while (!gone && !stillness.enough() &&
         av_read_frame(s.format.get(), packet.get()) >= 0) {
    const bool ours = packet->stream_index == s.stream;
    const int64_t time = packet->pts != AV_NOPTS_VALUE   ? packet->pts
                         : packet->dts != AV_NOPTS_VALUE ? packet->dts
                                                         : 0;
    const bool goes_on =
        !ours || stillness.take(
                     packet->size, (packet->flags & AV_PKT_FLAG_KEY) != 0,
                     av_rescale_q(time, video->time_base, AVRational{1, 1000}));
    const int64_t at = packet->pos;
    av_packet_unref(packet.get());
    if (!goes_on || at > kFarthest) break;
  }
  if (gone) return std::nullopt;
  return stillness.still();
}

qint64 SoftFrames::keyAfter(qint64 key) const {
  if (!state_) return -1;
  AVStream* stream = state_->format->streams[state_->stream];
  const AVRational in_ms{1, 1000};
  // One past it, whatever the rounding to ms took.
  const int64_t past = av_rescale_q(key + 2, in_ms, stream->time_base);
  const int index = av_index_search_timestamp(stream, past, 0);
  const AVIndexEntry* entry =
      index < 0 ? nullptr : avformat_index_get_entry(stream, index);
  if (!entry || !(entry->flags & AVINDEX_KEYFRAME)) return -1;
  const int64_t next = av_rescale_q(entry->timestamp, stream->time_base, in_ms);
  return next > key ? next : -1;
}

QImage SoftFrames::decode(QSize room) {
  if (!state_ || !state_->key || room.isEmpty()) return QImage();
  State& s = *state_;
  avcodec_flush_buffers(s.decoder.get());
  vreduce::Packet packet = std::move(s.key);
  vreduce::Frame frame = vreduce::make_frame();
  // The key frame alone, and "no more": the decoder gives it now, instead of
  // holding it back until the frames shown before it could have come.
  bool got = avcodec_send_packet(s.decoder.get(), packet.get()) >= 0;
  if (got) {
    avcodec_send_packet(s.decoder.get(), nullptr);
    got = avcodec_receive_frame(s.decoder.get(), frame.get()) == 0;
  }
  if (!got) {
    // One that wants more than its key frame: what follows it, too.
    avcodec_flush_buffers(s.decoder.get());
    got = avcodec_send_packet(s.decoder.get(), packet.get()) >= 0 &&
          avcodec_receive_frame(s.decoder.get(), frame.get()) == 0;
    av_packet_unref(packet.get());
  }
  for (int read = 0; !got && read < kMaxPackets; ++read) {
    const int status = av_read_frame(s.format.get(), packet.get());
    // At the end, what the decoder still holds.
    if (status < 0) {
      avcodec_send_packet(s.decoder.get(), nullptr);
      got = avcodec_receive_frame(s.decoder.get(), frame.get()) == 0;
      break;
    }
    if (packet->stream_index == s.stream &&
        avcodec_send_packet(s.decoder.get(), packet.get()) >= 0) {
      got = avcodec_receive_frame(s.decoder.get(), frame.get()) == 0;
    }
    av_packet_unref(packet.get());
  }
  if (!got || frame->width <= 0 || frame->height <= 0) return QImage();

  // Scaled down to fit the room (never up), then turned: on its side, the
  // room is measured lying down too.
  if (std::lround(s.turn / 90) % 2 != 0) room.transpose();
  const double scale =
      std::min({1.0, static_cast<double>(room.width()) / frame->width,
                static_cast<double>(room.height()) / frame->height});
  const int width = std::max(1, static_cast<int>(frame->width * scale));
  const int height = std::max(1, static_cast<int>(frame->height * scale));
  s.scaler.reset(sws_getCachedContext(
      s.scaler.release(), frame->width, frame->height,
      static_cast<AVPixelFormat>(frame->format), width, height, AV_PIX_FMT_RGBA,
      s.scaling, nullptr, nullptr, nullptr));
  if (!s.scaler) return QImage();
  QImage image(width, height, QImage::Format_RGBA8888);
  if (image.isNull()) return QImage();
  uint8_t* planes[] = {image.bits()};
  const int strides[] = {static_cast<int>(image.bytesPerLine())};
  if (sws_scale(s.scaler.get(), frame->data, frame->linesize, 0, frame->height,
                planes, strides) <= 0) {
    return QImage();
  }
  if (s.turn != 0) image = image.transformed(QTransform().rotate(s.turn));
  return image;
}

bool SoftFrames::writeKeyFrame(qint64 at_ms, const QString& file, QSize room) {
  const QImage image = keyFrame(at_ms, room);
  if (image.isNull()) return false;
  if (image.save(file, "JPEG", kJpegQuality)) return true;
  QFile::remove(file);  // No half-written picture.
  return false;
}

}  // namespace owl::media::thumbs
