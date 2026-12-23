// SPDX-License-Identifier: BSD-3-Clause

/**
 * @file
 * The ffmpeg and the ffprobe yt-dlp runs on Android, a program of their own
 * (CMakeLists.txt makes it `libffmpeg.so` and `libffprobe.so`, the names
 * youtubedl-android looks for; the user, 2026-12-23: "troca o FFmpeg do
 * yt-dlp pelo do player").
 *
 * FFmpeg's own programs, `libffmpeg_tool.so` and `libffprobe_tool.so` beside
 * it, load the player's libraries, which sit in this same folder. The
 * environment yt-dlp runs in names the Python's libraries alone, with a
 * libc++ of their own: this puts the folder first and becomes the program.
 */

#include <unistd.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

namespace {

/** This program's file: argv[0] when it is a path, else what Linux says. */
std::string ownPath(const char* name) {
  const std::string_view given = name ? name : "";
  if (given.starts_with('/')) return std::string(given);
  std::array<char, 4096> path{};
  const ssize_t size = readlink("/proc/self/exe", path.data(), path.size());
  return size > 0 ? std::string(path.data(), static_cast<std::size_t>(size))
                  : std::string(given);
}

}  // namespace

int main(int argc, char** argv) {
  constexpr std::string_view kSuffix = ".so";
  constexpr const char* kLibraries = "LD_LIBRARY_PATH";
  std::string program = ownPath(argc > 0 ? argv[0] : nullptr);
  const std::size_t slash = program.rfind('/');
  if (slash == std::string::npos || !program.ends_with(kSuffix)) {
    std::fprintf(stderr, "%s: not in the app's library folder\n",
                 program.c_str());
    return 127;
  }
  std::string libraries = program.substr(0, slash);
  if (const char* others = std::getenv(kLibraries); others && *others) {
    libraries.append(":").append(others);
  }
  setenv(kLibraries, libraries.c_str(), 1);
  program.replace(program.size() - kSuffix.size(), kSuffix.size(), "_tool.so");
  execv(program.c_str(), argv);
  std::perror(program.c_str());
  return 127;
}
