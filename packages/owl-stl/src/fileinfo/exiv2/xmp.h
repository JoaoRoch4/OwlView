// SPDX-License-Identifier: BSD-3-Clause

// owl-stl::fileinfo's wrapper of Exiv2's XMP (private: no public header
// names an Exiv2 type). It reads the XMP inside a picture, or decodes a
// packet (a GIF's, a sidecar's), into plain strings; every Exiv2::Error
// stays here and comes out as std::nullopt, so a corrupt file never brings
// a reader down. Compiled only with OWL_STL_EXIV2
// (src/fileinfo/CMakeLists.txt).

#ifndef STL_FILEINFO_EXIV2_XMP_H
#define STL_FILEINFO_EXIV2_XMP_H

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace stl::fileinfo::exiv2 {

/**
 * An XMP packet's properties by Exiv2's key (Xmp.dc.subject,
 * Xmp.qtmp.post): an array's items in order (a bag, a sequence, an
 * alternative), or a text as its one value.
 */
using XmpValues = std::map<std::string, std::vector<std::string>, std::less<>>;

/**
 * Exiv2's XMP toolkit and the OwlView's namespace (kOwlXmpNamespace, as
 * kOwlXmpPrefix), once for the process. The readers below call it.
 */
void setUp();

/**
 * The XMP inside the picture at path (JPEG, PNG, WebP, TIFF...): empty
 * when it has none; std::nullopt when Exiv2 can't read the file.
 */
[[nodiscard]] std::optional<XmpValues> embeddedXmp(std::string_view path);

/** packet, an XMP packet, decoded; std::nullopt when it isn't one. */
[[nodiscard]] std::optional<XmpValues> decodeXmp(std::string_view packet);

/** The first value of key in xmp; none when absent or empty. */
[[nodiscard]] std::optional<std::string> first(const XmpValues& xmp,
                                               std::string_view key);

}  // namespace stl::fileinfo::exiv2

#endif  // STL_FILEINFO_EXIV2_XMP_H
