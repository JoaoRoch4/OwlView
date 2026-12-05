// SPDX-License-Identifier: BSD-3-Clause

#ifndef SEENDATA_H
#define SEENDATA_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace owl::library {

// What history.json and online.json hold, read and written by reflect-cpp as
// they are: each list a file of its own, newest first. A field a later
// version adds reads as its default from an older file (rfl::DefaultIfMissing).

struct SavedSeen {
  std::string source;
  int64_t seen_at = 0;              /**< When it played, in s since 1970. */
  std::optional<std::string> title; /**< A link's, from its page. */
  int64_t duration = -1;
  std::optional<double> aspect; /**< The thumbnail's width / height. */
};

struct SavedSeenList {
  int version = 1;
  std::vector<SavedSeen> entries; /**< Newest first. */
};

}  // namespace owl::library

#endif  // SEENDATA_H
