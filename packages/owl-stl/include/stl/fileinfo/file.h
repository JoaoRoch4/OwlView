// SPDX-License-Identifier: BSD-3-Clause

// What any file holds, media or not (owl-stl::fileinfo): its name, where it
// is, its size and dates, and what the media share (copyright, rating,
// comment, tags). Each field std::optional and empty when unknown.

#ifndef STL_FILEINFO_FILE_H
#define STL_FILEINFO_FILE_H

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace stl::fileinfo {

/** What a file is, by its content (classify(), Fase 2e). */
enum class Kind {
  kFile, /**< Not media: only FileInfoData. */
  kVideo,
  kAudio,
  kImage,
};

/** What the file system knows of a file. */
struct FileInfoData {
  std::optional<std::string> name;      /**< With its extension. */
  std::optional<std::string> folder;    /**< The folder it is in. */
  std::optional<std::string> path;      /**< Where it is, whole. */
  std::optional<std::string> extension; /**< Lowercase, no dot: mkv. */
  std::optional<std::string> fileType;  /**< What the type is: a MIME name. */
  std::optional<std::uint64_t> size;    /**< Bytes. */
  std::optional<std::chrono::system_clock::time_point> created;
  std::optional<std::chrono::system_clock::time_point> modified;
  std::optional<std::chrono::system_clock::time_point> accessed;
  std::optional<bool> hidden; /**< Set only when it is hidden. */
  /** Where it came from (a download's page, a post): a URL. */
  std::optional<std::string> origin;
};

/** What every kind of media can carry (MediaInfoWindowModel). */
struct MediaInfoData {
  std::optional<std::string> title;
  std::optional<std::string> subtitle;
  std::optional<std::string> copyright;
  std::optional<int> rating; /**< 1 to 5 stars; 0 (no rating) is none. */
  std::optional<std::string> colorLabel;  /**< red, green... */
  std::optional<std::string> creatorTool; /**< The software that made it. */
  std::optional<std::string> comment;
  std::vector<std::string> tags; /**< Keywords, the posts' tags. */
};

/**
 * What the file system says of path (a local path, std::filesystem): the
 * name, folder, extension, size, dates and whether it is hidden. A field
 * the system can't give stays empty; nothing for a path that isn't there.
 */
[[nodiscard]] std::optional<FileInfoData> readFile(std::string_view path);

}  // namespace stl::fileinfo

#endif  // STL_FILEINFO_FILE_H
