// SPDX-License-Identifier: BSD-3-Clause

// XMP inside a GIF (owl-stl::fileinfo, private), as the XMP specification
// (part 3) defines it: an application extension "XMP DataXMP" whose data is
// the packet itself, not split into sub-blocks, then a 258-byte "magic
// trailer" that lets a GIF reader skip it. Exiv2 reads no metadata from a
// GIF, so the packet is found here and decoded by the Exiv2 wrapper. The
// reading half of the OwlView's src/library/post/gifxmp.cpp, which writes
// it, in plain C++.

#ifndef STL_FILEINFO_IMAGE_GIFXMP_H
#define STL_FILEINFO_IMAGE_GIFXMP_H

#include <optional>
#include <string>
#include <string_view>

namespace stl::fileinfo::image {

/**
 * The packet in gif's XMP extension, gif being a whole GIF file's bytes.
 * std::nullopt when gif is no GIF, has no XMP extension, or ends before its
 * trailer (0x3B); of several extensions, the last.
 */
[[nodiscard]] std::optional<std::string> gifXmp(std::string_view gif);

}  // namespace stl::fileinfo::image

#endif  // STL_FILEINFO_IMAGE_GIFXMP_H
