// SPDX-License-Identifier: BSD-3-Clause

#ifndef OPUSFILE_H
#define OPUSFILE_H

#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <vector>

namespace owl::presentation::sounds {

/** Sound as it is played: 16-bit samples at 48 kHz, the channels in turn. */
struct Pcm {
  /** Opus always decodes to it. */
  static constexpr int kRate = 48000;

  int channels = 0;
  std::vector<std::int16_t> samples;
};

/**
 * A whole .opus file (Ogg, RFC 7845; mono or stereo) decoded by libopus, or
 * why it couldn't be. libopus knows packets only, so the Ogg pages are read
 * here: one stream, for the short files built into the app.
 */
std::expected<Pcm, std::string> decodeOpusFile(
    std::span<const unsigned char> file);

}  // namespace owl::presentation::sounds

#endif  // OPUSFILE_H
