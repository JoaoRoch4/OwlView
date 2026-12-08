// SPDX-License-Identifier: BSD-3-Clause

#include "stl/fileinfo/file.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <system_error>

#include "stl/fileinfo/present.h"

namespace stl::fileinfo {

namespace {

/** ASCII lowercase: extensions are ASCII, and a locale is not wanted. */
std::string lowercase(std::string text) {
  std::ranges::transform(text, text.begin(), [](char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  });
  return text;
}

}  // namespace

/**
 * The portable std::filesystem only: the modification time, the size of a
 * regular file, and hidden by the POSIX rule (a name that starts with a
 * dot). Creation and access times need each system's own API (statx,
 * GetFileTime) and stay empty here: a UI that knows them fills them in.
 */
std::optional<FileInfoData> readFile(std::string_view path) {
  namespace fs = std::filesystem;
  const fs::path where{std::string(path)};
  std::error_code error;
  const fs::file_status status = fs::status(where, error);
  if (error || !fs::exists(status)) return std::nullopt;

  FileInfoData info;
  info.path = presentText(where.string());
  const std::string name = where.filename().string();
  info.name = presentText(name);
  info.folder = presentText(where.parent_path().string());
  std::string extension = where.extension().string();
  if (extension.starts_with('.')) extension.erase(0, 1);
  if (!extension.empty()) info.extension = lowercase(std::move(extension));
  if (fs::is_regular_file(status)) {
    const std::uintmax_t size = fs::file_size(where, error);
    if (!error) info.size = size;
  }
  const fs::file_time_type written = fs::last_write_time(where, error);
  if (!error) {
    info.modified =
        std::chrono::time_point_cast<std::chrono::system_clock::duration>(
            std::chrono::file_clock::to_sys(written));
  }
  if (name.starts_with('.')) info.hidden = true;
  return info;
}

}  // namespace stl::fileinfo
