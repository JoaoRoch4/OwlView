// SPDX-License-Identifier: BSD-3-Clause

#include "softframes.h"

#include <QFile>
#include <QTransform>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "reduce/av.hpp"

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

}  // namespace

struct SoftFrames::State {
  std::unique_ptr<AVFormatContext, InputClose> format;
  vreduce::CodecContext decoder;
  std::unique_ptr<SwsContext, ScalerFree> scaler;
  int stream = -1;
  /** Clockwise degrees the picture turns to show (the display matrix). */
  double turn = 0;
};

SoftFrames::SoftFrames(const QString& path) {
  AVFormatContext* opened = nullptr;
  if (avformat_open_input(&opened, path.toUtf8().constData(), nullptr,
                          nullptr) < 0) {
    return;
  }
  auto state = std::make_unique<State>();
  state->format.reset(opened);
  if (avformat_find_stream_info(opened, nullptr) < 0) return;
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
  state->decoder->thread_count = 4;
  state->decoder->thread_type = FF_THREAD_SLICE;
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
  if (!state_ || room.isEmpty()) return QImage();
  State& s = *state_;
  const AVStream* stream = s.format->streams[s.stream];
  const int64_t target =
      av_rescale_q(at_ms, AVRational{1, 1000}, stream->time_base);
  if (av_seek_frame(s.format.get(), s.stream, target, AVSEEK_FLAG_BACKWARD) <
      0) {
    return QImage();
  }
  avcodec_flush_buffers(s.decoder.get());
  vreduce::Packet packet = vreduce::make_packet();
  vreduce::Frame frame = vreduce::make_frame();
  bool got = false;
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
      SWS_BILINEAR, nullptr, nullptr, nullptr));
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
