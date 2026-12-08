// SPDX-License-Identifier: BSD-3-Clause

// What makes a field present (owl-stl::fileinfo): a field shows only when
// the file really has it. FFmpeg, TagLib and Exiv2 each say "unknown" in
// their own way (0, 0/1, "und", "----"...); every reader turns those into
// std::nullopt through the rules here, so no window ever draws an empty
// label, an "N/A" or a 0 that means nothing. A real zero stays a value:
// only a library's sentinel goes. The rules per field are listed in
// docs/fileinfo-presence.md of the OwlView.

#ifndef STL_FILEINFO_PRESENT_H
#define STL_FILEINFO_PRESENT_H

#include <concepts>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace stl::fileinfo {

/**
 * A fraction as FFmpeg keeps them (an aspect ratio, a frame rate): both
 * parts above zero, or it is not there (presentFraction()).
 */
struct Fraction {
  std::int64_t num = 0; /**< The numerator, above zero. */
  std::int64_t den = 1; /**< The denominator, above zero. */

  /** The fraction's value. */
  [[nodiscard]] constexpr double value() const {
    return static_cast<double>(num) / static_cast<double>(den);
  }

  friend constexpr bool operator==(const Fraction&, const Fraction&) = default;
};

/**
 * Whether text, already trimmed, is a word a library writes for "unknown":
 * unknown, unspecified, undefined, none, und (a language), n/a, and
 * Exiv2's ---- and (0), in any case. A longer text that only contains one
 * (Unknown Pleasures) is real.
 */
[[nodiscard]] bool isUnknownWord(std::string_view text);

/**
 * Text as a library gave it, trimmed of spaces, line breaks and the NULs
 * EXIF pads its fields with; std::nullopt when nothing is left or it is an
 * unknown word (isUnknownWord()).
 */
[[nodiscard]] std::optional<std::string> presentText(std::string_view raw);

/**
 * A count, size, rate or length that is only real above zero (FFmpeg's
 * bit_rate, sample_rate, nb_frames and codec_tag, TagLib's year() and
 * track()); NaN is not either.
 */
template <typename T>
  requires std::integral<T> || std::floating_point<T>
[[nodiscard]] constexpr std::optional<T> presentPositive(T value) {
  if (value > T{0}) return value;
  return std::nullopt;
}

/** A fraction with both parts above zero; FFmpeg's 0/1 and 0/0 are none. */
[[nodiscard]] constexpr std::optional<Fraction> presentFraction(
    std::int64_t num, std::int64_t den) {
  if (num > 0 && den > 0) return Fraction{.num = num, .den = den};
  return std::nullopt;
}

}  // namespace stl::fileinfo

#endif  // STL_FILEINFO_PRESENT_H
