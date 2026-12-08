// SPDX-License-Identifier: BSD-3-Clause

// owl-stl::fileinfo's wrapper of FFmpeg (private: no public header names an
// FFmpeg type). It opens an input with RAII and a timeout, and turns every
// FFmpeg sentinel the readers meet into std::nullopt, so the readers only
// ever see a value that is really in the file.

#ifndef STL_FILEINFO_FFMPEG_AVINPUT_H
#define STL_FILEINFO_FFMPEG_AVINPUT_H

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavcodec/packet.h>
#include <libavformat/avformat.h>
#include <libavutil/dict.h>
#include <libavutil/rational.h>
}

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stl/fileinfo/present.h"
#include "stl/fileinfo/source.h"

namespace stl::fileinfo::ffmpeg {

/**
 * An open input: the format context and the deadline its interrupt
 * callback reads. The context is declared last, so it closes first, while
 * the deadline it points at still exists.
 */
class Input {
 public:
  /**
   * Opens location (a path or a URL) and reads its streams' parameters;
   * an Input that is not open() when FFmpeg can't.
   */
  Input(std::string_view location, const ProbeOptions& options);

  /** Whether the input opened and its streams were read. */
  [[nodiscard]] bool open() const { return context_ != nullptr; }

  /** The format context; only when open(). */
  [[nodiscard]] const AVFormatContext& context() const { return *context_; }

  /** The context's streams, in the container's order. */
  [[nodiscard]] std::vector<const AVStream*> streams() const;

  /**
   * The input's main stream of type, past cover pictures (an mp3's or an
   * mp4's attached picture is a "video" stream, but not the video).
   */
  [[nodiscard]] const AVStream* best(AVMediaType type) const;

  /** av_guess_sample_aspect_ratio() of one of this input's streams. */
  [[nodiscard]] AVRational sampleAspect(const AVStream& stream) const;

  /** av_guess_frame_rate() of one of this input's streams. */
  [[nodiscard]] AVRational frameRate(const AVStream& stream) const;

 private:
  /**
   * The context's own (non-const) stream of stream's index: FFmpeg's
   * guessing functions take non-const pointers but only read them.
   */
  [[nodiscard]] AVStream* own(const AVStream& stream) const;

  struct Closer {
    void operator()(AVFormatContext* context) const;
  };
  /** When FFmpeg gives up waiting (steady clock); none for a local file. */
  std::unique_ptr<std::chrono::steady_clock::time_point> deadline_;
  std::unique_ptr<AVFormatContext, Closer> context_;
};

/** The value of key in dictionary, trimmed; none when absent or unknown. */
[[nodiscard]] std::optional<std::string> tag(const AVDictionary* dictionary,
                                             const char* key);

/**
 * A name an FFmpeg lookup returned (avcodec_get_name(),
 * av_color_space_name()...); none for nullptr or an unknown word.
 */
[[nodiscard]] std::optional<std::string> name(const char* text);

/** The stream's side data of type, from its codec parameters; or nullptr. */
[[nodiscard]] const AVPacketSideData* sideData(const AVStream& stream,
                                               AVPacketSideDataType type);

/** A codec tag as its four characters (avc1, hvc1); none for 0. */
[[nodiscard]] std::optional<std::string> fourcc(std::uint32_t codecTag);

/**
 * A time in time_base units as microseconds; none for AV_NOPTS_VALUE, a
 * negative time or a time base of 0.
 */
[[nodiscard]] std::optional<std::chrono::microseconds> time(
    std::int64_t value, AVRational timeBase);

/** A rational with both parts above zero; FFmpeg's 0/1 and 0/0 are none. */
[[nodiscard]] std::optional<Fraction> fraction(AVRational rational);

/** A stream's codec name (h264, aac, subrip); none for AV_CODEC_ID_NONE. */
[[nodiscard]] std::optional<std::string> codecName(
    const AVCodecParameters& parameters);

/** The codec's profile name (High, Main 10, LC); none when unknown. */
[[nodiscard]] std::optional<std::string> profileName(
    const AVCodecParameters& parameters);

/** A stream's bit rate in bits per second; none when FFmpeg says 0. */
[[nodiscard]] std::optional<std::int64_t> bitRate(const AVStream& stream);

}  // namespace stl::fileinfo::ffmpeg

#endif  // STL_FILEINFO_FFMPEG_AVINPUT_H
