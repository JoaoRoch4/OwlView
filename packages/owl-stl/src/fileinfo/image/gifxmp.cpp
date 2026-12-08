// SPDX-License-Identifier: BSD-3-Clause

#include "gifxmp.h"

#include <array>
#include <cstddef>

namespace stl::fileinfo::image {

namespace {

/** The application extension's id and code. */
constexpr std::string_view kXmpId{"XMP DataXMP"};
constexpr std::size_t kTrailerSize = 258;

/**
 * The magic trailer: 0x01, a ramp from 0xFF down to 0x00, then 0x00.
 * Whatever byte a sub-block reader lands on in the packet, the ramp takes
 * it to the terminator.
 */
constexpr std::array<char, kTrailerSize> magicTrailer() {
  std::array<char, kTrailerSize> trailer{};
  trailer[0] = '\x01';
  for (std::size_t i = 0; i < 256; ++i) {
    trailer[1 + i] = static_cast<char>(static_cast<unsigned char>(0xFF - i));
  }
  trailer[kTrailerSize - 1] = '\0';
  return trailer;
}
constexpr std::array<char, kTrailerSize> kTrailer = magicTrailer();

/** The byte at i, as a number. */
unsigned byteAt(std::string_view gif, std::size_t i) {
  return static_cast<unsigned char>(gif[i]);
}

/**
 * Past a run of sub-blocks starting at i (each a size byte and that many
 * bytes, a 0 size ending them); none if the bytes end first.
 */
std::optional<std::size_t> pastSubBlocks(std::string_view gif, std::size_t i) {
  while (i < gif.size()) {
    const unsigned size = byteAt(gif, i);
    ++i;
    if (size == 0) return i;
    i += size;
  }
  return std::nullopt;
}

/** A colour table's size from a packed byte (present if its top bit is on). */
std::size_t tableSize(unsigned packed) {
  if ((packed & 0x80U) == 0) return 0;
  return 3 * (std::size_t{1} << ((packed & 0x07U) + 1));
}

}  // namespace

/**
 * Walks the blocks as the app's layoutOf() does, to the trailer: the
 * header and the global colour table, then extensions (0x21) and images
 * (0x2C, a descriptor, a local table and the LZW data). Bytes that break
 * that layout are no GIF, and give nothing.
 */
std::optional<std::string> gifXmp(std::string_view gif) {
  if (gif.size() < 13 ||
      !(gif.starts_with("GIF87a") || gif.starts_with("GIF89a"))) {
    return std::nullopt;
  }
  const std::string_view trailer(kTrailer.data(), kTrailer.size());
  std::optional<std::string> packet;
  std::size_t i = 13 + tableSize(byteAt(gif, 10));
  while (i < gif.size()) {
    const unsigned block = byteAt(gif, i);
    if (block == 0x3B) return packet;
    if (block == 0x21) {  // An extension: label, then sub-blocks.
      if (i + 2 > gif.size()) return std::nullopt;
      const std::size_t data = i + 3 + kXmpId.size();
      const bool xmp = byteAt(gif, i + 1) == 0xFF && data <= gif.size() &&
                       byteAt(gif, i + 2) == kXmpId.size() &&
                       gif.substr(i + 3, kXmpId.size()) == kXmpId;
      if (xmp) {
        // Its end is the magic trailer itself: a sub-block reader would
        // stop on the ramp's own 0x00 if the packet's bytes led it there.
        const std::size_t end = gif.find(trailer, data);
        if (end == std::string_view::npos) return std::nullopt;
        packet = std::string(gif.substr(data, end - data));
        i = end + kTrailerSize;
      } else {
        const std::optional<std::size_t> past = pastSubBlocks(gif, i + 2);
        if (!past) return std::nullopt;
        i = *past;
      }
    } else if (block == 0x2C) {  // An image: descriptor, table, LZW data.
      if (i + 11 > gif.size()) return std::nullopt;
      i += 10 + tableSize(byteAt(gif, i + 9));
      if (i >= gif.size()) return std::nullopt;
      // Past the LZW minimum code size.
      const std::optional<std::size_t> past = pastSubBlocks(gif, i + 1);
      if (!past) return std::nullopt;
      i = *past;
    } else {
      return std::nullopt;
    }
  }
  return std::nullopt;
}

}  // namespace stl::fileinfo::image
