// SPDX-License-Identifier: BSD-3-Clause

#include "avinput.h"

extern "C" {
#include <libavcodec/codec_desc.h>
#include <libavutil/avutil.h>
}

#include <array>
#include <charconv>
#include <memory>
#include <span>
#include <system_error>

namespace stl::fileinfo::ffmpeg {

namespace {

/**
 * FFmpeg's interrupt callback: non-zero once the deadline has passed, and
 * the blocking read in progress gives up.
 */
int pastDeadline(void* opaque) {
  const auto* deadline =
      static_cast<const std::chrono::steady_clock::time_point*>(opaque);
  return std::chrono::steady_clock::now() > *deadline ? 1 : 0;
}

}  // namespace

void Input::Closer::operator()(AVFormatContext* context) const {
  avformat_close_input(&context);
}

Input::Input(std::string_view location, const ProbeOptions& options) {
  AVFormatContext* raw = avformat_alloc_context();
  if (raw == nullptr) return;
  if (isUrl(location)) {
    deadline_ = std::make_unique<std::chrono::steady_clock::time_point>(
        std::chrono::steady_clock::now() + options.timeout);
    raw->interrupt_callback = {&pastDeadline, deadline_.get()};
  }
  // avformat_open_input frees raw itself when it fails.
  const std::string name(location);
  if (avformat_open_input(&raw, name.c_str(), nullptr, nullptr) < 0) return;
  std::unique_ptr<AVFormatContext, Closer> context(raw);
  if (avformat_find_stream_info(raw, nullptr) < 0) return;
  context_ = std::move(context);
}

std::vector<const AVStream*> Input::streams() const {
  if (!open()) return {};
  // FFmpeg's C array of streams, seen through a span of its own length.
  const std::span<AVStream* const> all(context_->streams, context_->nb_streams);
  return {all.begin(), all.end()};
}

const AVStream* Input::best(AVMediaType type) const {
  if (!open()) return nullptr;
  const int index =
      av_find_best_stream(context_.get(), type, -1, -1, nullptr, 0);
  if (index < 0) return nullptr;
  const AVStream* stream = std::span<AVStream* const>(
      context_->streams, context_->nb_streams)[static_cast<std::size_t>(index)];
  // av_find_best_stream skips cover pictures already; this only guards a
  // file whose sole video stream is its cover.
  if ((stream->disposition & AV_DISPOSITION_ATTACHED_PIC) != 0) return nullptr;
  return stream;
}

AVStream* Input::own(const AVStream& stream) const {
  const std::span<AVStream* const> all(context_->streams, context_->nb_streams);
  const auto index = static_cast<std::size_t>(stream.index);
  return stream.index >= 0 && index < all.size() ? all[index] : nullptr;
}

AVRational Input::sampleAspect(const AVStream& stream) const {
  AVStream* mine = own(stream);
  if (mine == nullptr) return AVRational{0, 1};
  return av_guess_sample_aspect_ratio(context_.get(), mine, nullptr);
}

AVRational Input::frameRate(const AVStream& stream) const {
  AVStream* mine = own(stream);
  if (mine == nullptr) return AVRational{0, 1};
  return av_guess_frame_rate(context_.get(), mine, nullptr);
}

std::optional<std::string> tag(const AVDictionary* dictionary,
                               const char* key) {
  // No AV_DICT_MATCH_CASE: Matroska writes TITLE, MP4 title.
  const AVDictionaryEntry* entry = av_dict_get(dictionary, key, nullptr, 0);
  if (entry == nullptr || entry->value == nullptr) return std::nullopt;
  return presentText(entry->value);
}

std::optional<std::string> name(const char* text) {
  if (text == nullptr) return std::nullopt;
  return presentText(text);
}

const AVPacketSideData* sideData(const AVStream& stream,
                                 AVPacketSideDataType type) {
  const AVCodecParameters* parameters = stream.codecpar;
  if (parameters == nullptr) return nullptr;
  return av_packet_side_data_get(parameters->coded_side_data,
                                 parameters->nb_coded_side_data, type);
}

std::optional<std::string> fourcc(std::uint32_t codecTag) {
  if (codecTag == 0) return std::nullopt;
  // Not av_fourcc2str: a macro with a C compound literal.
  std::array<char, AV_FOURCC_MAX_STRING_SIZE> text{};
  av_fourcc_make_string(text.data(), codecTag);
  return presentText(text.data());
}

std::optional<std::chrono::microseconds> time(std::int64_t value,
                                              AVRational timeBase) {
  if (value == AV_NOPTS_VALUE || value < 0 || timeBase.num <= 0 ||
      timeBase.den <= 0) {
    return std::nullopt;
  }
  return std::chrono::microseconds(
      av_rescale_q(value, timeBase, AVRational{1, AV_TIME_BASE}));
}

std::optional<Fraction> fraction(AVRational rational) {
  return presentFraction(rational.num, rational.den);
}

std::optional<std::string> codecName(const AVCodecParameters& parameters) {
  // A codec FFmpeg has no descriptor for is named "unknown_codec".
  if (parameters.codec_id == AV_CODEC_ID_NONE ||
      avcodec_descriptor_get(parameters.codec_id) == nullptr) {
    return std::nullopt;
  }
  return name(avcodec_get_name(parameters.codec_id));
}

std::optional<std::string> profileName(const AVCodecParameters& parameters) {
  if (parameters.profile == AV_PROFILE_UNKNOWN) return std::nullopt;
  return name(avcodec_profile_name(parameters.codec_id, parameters.profile));
}

std::optional<std::int64_t> bitRate(const AVStream& stream) {
  if (stream.codecpar != nullptr && stream.codecpar->bit_rate > 0) {
    return stream.codecpar->bit_rate;
  }
  // Matroska keeps a stream's rate in its statistics tags (mkvmerge's BPS).
  const std::optional<std::string> bps = tag(stream.metadata, "BPS");
  if (!bps) return std::nullopt;
  const std::string_view text = *bps;
  std::int64_t value = 0;
  const char* last = std::to_address(text.end());
  const auto [end, error] = std::from_chars(text.data(), last, value);
  if (error != std::errc{} || end != last) return std::nullopt;
  return presentPositive(value);
}

}  // namespace stl::fileinfo::ffmpeg
