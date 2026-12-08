// SPDX-License-Identifier: BSD-3-Clause

#include "stl/fileinfo/present.h"

#include <algorithm>
#include <array>

namespace stl::fileinfo {

namespace {

/** What a library pads or wraps a text with: never part of the value. */
constexpr std::string_view kBlank{" \t\r\n\v\f\0", 7};

/** The words for "unknown", lowercase. */
constexpr std::array<std::string_view, 8> kUnknownWords = {
    "unknown", "unspecified", "undefined", "none", "und", "n/a", "----", "(0)",
};

/** ASCII lowercase: the unknown words are ASCII, and a locale is not. */
constexpr char lower(char c) {
  return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

}  // namespace

bool isUnknownWord(std::string_view text) {
  return std::ranges::any_of(kUnknownWords, [text](std::string_view word) {
    return std::ranges::equal(
        text, word, [](char a, char b) { return lower(a) == lower(b); });
  });
}

std::optional<std::string> presentText(std::string_view raw) {
  const std::size_t first = raw.find_first_not_of(kBlank);
  if (first == std::string_view::npos) return std::nullopt;
  const std::size_t last = raw.find_last_not_of(kBlank);
  const std::string_view text = raw.substr(first, last - first + 1);
  if (isUnknownWord(text)) return std::nullopt;
  return std::string(text);
}

}  // namespace stl::fileinfo
