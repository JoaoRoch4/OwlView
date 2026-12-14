// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEMORYDUMP_H
#define MEMORYDUMP_H

#include <QString>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/**
 * The process's virtual memory as MessagePack (the user, 2026-12-14: "criar
 * um dump de memoria virtual em bin com o reflect"): each region of
 * `/proc/self/smaps`, written by owl::serial (reflect-cpp) into the app's
 * memory folder, the newest kKept kept. MemoryCare takes one after each
 * release, on its worker. Plain structs, so owl::serial::load() reads a
 * dump back (a tool, a test, the debug bridge).
 */
namespace owl::core::memorydump {

/** How many dumps a folder keeps: the oldest go past it. */
inline constexpr int kKept = 10;

/** One mapping: its addresses, rights, file and what it takes, in kB. */
struct Region {
  std::uint64_t start = 0;
  std::uint64_t end = 0;
  std::string perms; /**< As the kernel writes them, as `r-xp`. */
  std::string path;  /**< The file, `[heap]`, `[anon:…]`, or empty. */
  std::uint64_t size_kb = 0;
  std::uint64_t rss_kb = 0;
  std::uint64_t pss_kb = 0;
  std::uint64_t private_dirty_kb = 0;
  std::uint64_t swap_kb = 0;
  bool operator==(const Region&) const = default;
};

/** The process at one moment. */
struct Dump {
  std::int64_t taken_ms = 0; /**< Since 1970, local clock. */
  std::string reason;        /**< Why: `closed`, `background`… */
  std::uint64_t rss_kb = 0;  /**< The regions' Rss, summed. */
  std::vector<Region> regions;
  bool operator==(const Dump&) const = default;
};

/** The regions of an smaps text; a line it cannot read is skipped. */
std::vector<Region> parseSmaps(std::string_view text);

/** This process now (reads `/proc/self/smaps`; slow: never on the GUI). */
Dump take(std::string reason);

/** The n paths that hold most, summed by path (`[anon]` for none). */
std::vector<std::pair<std::string, std::uint64_t>> topByRss(const Dump& dump,
                                                            int n);

/** The file a dump goes to: `yyyyMMdd-HHmmss-zzz-<reason>.bin`. */
QString fileName(const Dump& dump);

/**
 * Writes dump into folder (made if missing) and drops the oldest past
 * kKept; the file's path, or empty if it could not be written.
 */
QString save(const QString& folder, const Dump& dump);

}  // namespace owl::core::memorydump

#endif  // MEMORYDUMP_H
