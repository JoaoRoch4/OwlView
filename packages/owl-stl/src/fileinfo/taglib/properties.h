// SPDX-License-Identifier: BSD-3-Clause

// owl-stl::fileinfo's wrapper of TagLib (private: no public header names a
// TagLib type). It opens a file with RAII and gives its tags as TagLib's
// unified properties, in UTF-8: a file TagLib can't open is std::nullopt.
// Compiled only with OWL_STL_TAGLIB (src/fileinfo/CMakeLists.txt).

#ifndef STL_FILEINFO_TAGLIB_PROPERTIES_H
#define STL_FILEINFO_TAGLIB_PROPERTIES_H

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace stl::fileinfo::taglib {

/**
 * A file's tags as TagLib's PropertyMap has them: each key (uppercase:
 * TITLE, ARTIST, an app's own QTMP_TAGS) with its values, in order.
 */
using Properties = std::map<std::string, std::vector<std::string>, std::less<>>;

/**
 * The properties of the file at path (TagLib knows the format by the
 * extension, then by the content). Values come as written: a tag is the
 * user's text, so nothing is trimmed nor dropped as "unknown". std::nullopt
 * when TagLib can't open the file or finds it invalid.
 */
[[nodiscard]] std::optional<Properties> properties(std::string_view path);

/** The first value of key in properties; none when absent or empty. */
[[nodiscard]] std::optional<std::string> first(const Properties& properties,
                                               std::string_view key);

}  // namespace stl::fileinfo::taglib

#endif  // STL_FILEINFO_TAGLIB_PROPERTIES_H
