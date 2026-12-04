// SPDX-License-Identifier: BSD-3-Clause

#include "gifxmp.h"

namespace owl::library::post {

namespace {

constexpr char kXmpId[] = "XMP DataXMP"; /**< Application id and code. */
constexpr qsizetype kIdSize = 11;
constexpr qsizetype kTrailerSize = 258; /**< 0x01, 0xFF..0x00, then 0x00. */

/**
 * The magic trailer: whatever byte a sub-block reader lands on in the
 * packet, the ramp takes it to the terminator.
 */
QByteArray magicTrailer() {
  QByteArray trailer;
  trailer.reserve(kTrailerSize);
  trailer.append(char(0x01));
  for (int byte = 0xFF; byte >= 0; --byte) trailer.append(char(byte));
  trailer.append(char(0x00));
  return trailer;
}

/**
 * Where a GIF's parts are: its trailer (0x3B), and its XMP extension if it
 * has one ([start, end)).
 */
struct GifLayout {
  qsizetype trailer = -1;
  qsizetype xmp_start = -1;
  qsizetype xmp_end = -1;
};

quint8 at(const QByteArray& gif, qsizetype i) { return quint8(gif[i]); }

/**
 * Past a run of sub-blocks starting at i (each a size byte and that many
 * bytes, a 0 size ending them); -1 if the bytes end first.
 */
qsizetype pastSubBlocks(const QByteArray& gif, qsizetype i) {
  while (i < gif.size()) {
    const quint8 size = at(gif, i);
    ++i;
    if (size == 0) return i;
    i += size;
  }
  return -1;
}

/** A colour table's size from a packed byte (present if its top bit is on). */
qsizetype tableSize(quint8 packed) {
  return (packed & 0x80) ? 3 * (qsizetype{1} << ((packed & 0x07) + 1)) : 0;
}

std::optional<GifLayout> layoutOf(const QByteArray& gif) {
  if (gif.size() < 13 ||
      !(gif.startsWith("GIF87a") || gif.startsWith("GIF89a"))) {
    return std::nullopt;
  }
  GifLayout layout;
  qsizetype i = 13 + tableSize(at(gif, 10));
  while (i < gif.size()) {
    const quint8 block = at(gif, i);
    if (block == 0x3B) {
      layout.trailer = i;
      return layout;
    }
    if (block == 0x21) {  // An extension: label, then sub-blocks.
      if (i + 2 > gif.size()) return std::nullopt;
      const qsizetype start = i;
      const bool xmp =
          at(gif, i + 1) == 0xFF && i + 3 + kIdSize <= gif.size() &&
          at(gif, i + 2) == kIdSize && gif.mid(i + 3, kIdSize) == kXmpId;
      if (xmp) {
        // Its end is the magic trailer itself: a sub-block reader would
        // stop on the ramp's own 0x00 if the packet's bytes led it there.
        const qsizetype trailer = gif.indexOf(magicTrailer(), i + 3 + kIdSize);
        if (trailer < 0) return std::nullopt;
        i = trailer + kTrailerSize;
        layout.xmp_start = start;
        layout.xmp_end = i;
      } else {
        i = pastSubBlocks(gif, i + 2);
        if (i < 0) return std::nullopt;
      }
    } else if (block == 0x2C) {  // An image: descriptor, table, LZW data.
      if (i + 11 > gif.size()) return std::nullopt;
      i += 10 + tableSize(at(gif, i + 9));
      i = i < gif.size() ? pastSubBlocks(gif, i + 1) : -1;  // Past LZW size.
      if (i < 0) return std::nullopt;
    } else {
      return std::nullopt;
    }
  }
  return std::nullopt;
}

}  // namespace

QByteArray gifWithXmp(const QByteArray& gif, const QByteArray& packet) {
  const std::optional<GifLayout> layout = layoutOf(gif);
  if (!layout) return {};
  QByteArray out = gif.left(layout->trailer);
  if (layout->xmp_start >= 0) {
    out.remove(layout->xmp_start, layout->xmp_end - layout->xmp_start);
  }
  // Extensions are GIF89a's.
  out.replace(0, 6, "GIF89a");
  out.append(char(0x21));
  out.append(char(0xFF));
  out.append(char(kIdSize));
  out.append(kXmpId, kIdSize);
  out.append(packet);
  out.append(magicTrailer());
  out.append(char(0x3B));
  return out;
}

std::optional<QByteArray> gifXmp(const QByteArray& gif) {
  const std::optional<GifLayout> layout = layoutOf(gif);
  if (!layout || layout->xmp_start < 0) return std::nullopt;
  const qsizetype data = layout->xmp_start + 3 + kIdSize;
  const qsizetype size = layout->xmp_end - data - kTrailerSize;
  if (size < 0 || gif.mid(data + size, kTrailerSize) != magicTrailer()) {
    return std::nullopt;
  }
  return gif.mid(data, size);
}

}  // namespace owl::library::post
