// SPDX-License-Identifier: BSD-3-Clause

// What a reader of owl-stl::fileinfo opens and how long it may wait.

#ifndef STL_FILEINFO_SOURCE_H
#define STL_FILEINFO_SOURCE_H

#include <chrono>
#include <string_view>

namespace stl::fileinfo {

/** How a reader opens a file or a stream. */
struct ProbeOptions {
  /**
   * How long FFmpeg may wait for a stream (http, https) before it gives up
   * with what it has: a server that stops answering never holds the
   * reader's thread for good. A local file never waits.
   */
  std::chrono::milliseconds timeout{10000};
};

/**
 * Whether location is a URL with a scheme (http://, https://, rtsp://)
 * rather than a path: FFmpeg opens both, TagLib and Exiv2 only paths.
 */
[[nodiscard]] constexpr bool isUrl(std::string_view location) {
  const std::size_t colon = location.find("://");
  if (colon == std::string_view::npos || colon == 0) return false;
  for (const char c : location.substr(0, colon)) {
    const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    const bool other =
        (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.';
    if (!letter && !other) return false;
  }
  return true;
}

}  // namespace stl::fileinfo

#endif  // STL_FILEINFO_SOURCE_H
