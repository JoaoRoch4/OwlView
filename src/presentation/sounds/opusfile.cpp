// SPDX-License-Identifier: BSD-3-Clause

#include "opusfile.h"

#include <opus.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string_view>

namespace owl::presentation::sounds {

namespace {

using Bytes = std::span<const unsigned char>;

/** Ogg's page: 27 bytes, a table of segment sizes, then the segments. */
constexpr std::size_t kPageHeader = 27;
constexpr std::size_t kGranuleAt = 6;
constexpr std::size_t kSegmentsAt = 26;
/** A segment this long goes on in the next one. */
constexpr unsigned char kFullSegment = 255;
/** OpusHead up to its channel mapping family. */
constexpr std::size_t kHeadSize = 19;
/** The longest Opus packet, 120 ms, in samples of a channel. */
constexpr int kMaxFrames = Pcm::kRate * 120 / 1000;

struct Stream {
  std::vector<std::vector<unsigned char>> packets;
  std::uint64_t end = 0; /**< The last page's granule: the last sample. */
};

std::uint64_t littleEndian(Bytes bytes) {
  std::uint64_t value = 0;
  for (std::size_t i = bytes.size(); i-- > 0;) value = value << 8U | bytes[i];
  return value;
}

bool startsWith(Bytes bytes, std::string_view text) {
  return bytes.size() >= text.size() &&
         std::ranges::equal(bytes.first(text.size()), text,
                            [](unsigned char byte, char letter) {
                              return byte == static_cast<unsigned char>(letter);
                            });
}

std::expected<Stream, std::string> readPages(Bytes file) {
  Stream stream;
  std::vector<unsigned char> packet;
  while (!file.empty()) {
    if (file.size() < kPageHeader || !startsWith(file, "OggS"))
      return std::unexpected("not an Ogg page");
    stream.end = littleEndian(file.subspan(kGranuleAt, 8));
    const std::size_t segments = file[kSegmentsAt];
    if (file.size() < kPageHeader + segments)
      return std::unexpected("an Ogg page cut short");
    const Bytes sizes = file.subspan(kPageHeader, segments);
    file = file.subspan(kPageHeader + segments);
    for (const unsigned char size : sizes) {
      if (file.size() < size) return std::unexpected("an Ogg page cut short");
      const Bytes segment = file.first(size);
      packet.insert(packet.end(), segment.begin(), segment.end());
      file = file.subspan(size);
      if (size == kFullSegment) continue;
      stream.packets.push_back(std::move(packet));
      packet.clear();
    }
  }
  return stream;
}

struct DecoderDeleter {
  void operator()(OpusDecoder* decoder) const { opus_decoder_destroy(decoder); }
};

}  // namespace

std::expected<Pcm, std::string> decodeOpusFile(Bytes file) {
  const auto stream = readPages(file);
  if (!stream) return std::unexpected(stream.error());
  // OpusHead, OpusTags, then the sound.
  const auto& packets = stream->packets;
  if (packets.size() < 3 || packets[0].size() < kHeadSize ||
      !startsWith(packets[0], "OpusHead"))
    return std::unexpected("not an Opus file");
  const Bytes head = packets[0];
  Pcm pcm{.channels = head[9], .samples = {}};
  if (pcm.channels < 1 || pcm.channels > 2)
    return std::unexpected("neither mono nor stereo");
  const auto channels = static_cast<std::size_t>(pcm.channels);
  const std::size_t skip = littleEndian(head.subspan(10, 2)) * channels;

  int error = OPUS_OK;
  const std::unique_ptr<OpusDecoder, DecoderDeleter> decoder(
      opus_decoder_create(Pcm::kRate, pcm.channels, &error));
  if (!decoder) return std::unexpected(opus_strerror(error));

  std::vector<std::int16_t> frames(kMaxFrames * channels);
  for (const auto& packet : std::span(packets).subspan(2)) {
    const int count = opus_decode(decoder.get(), packet.data(),
                                  static_cast<opus_int32>(packet.size()),
                                  frames.data(), kMaxFrames, 0);
    if (count < 0) return std::unexpected(opus_strerror(count));
    pcm.samples.insert(
        pcm.samples.end(), frames.begin(),
        frames.begin() + static_cast<std::ptrdiff_t>(count) * pcm.channels);
  }
  // The encoder's padding: the last packet's end, then the pre-skip.
  const std::uint64_t all = pcm.samples.size() / channels;
  pcm.samples.resize(std::min(stream->end, all) * channels);
  if (pcm.samples.size() <= skip) return std::unexpected("no sound in it");
  pcm.samples.erase(pcm.samples.begin(),
                    pcm.samples.begin() + static_cast<std::ptrdiff_t>(skip));
  return pcm;
}

}  // namespace owl::presentation::sounds
