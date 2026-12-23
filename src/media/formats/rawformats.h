// SPDX-License-Identifier: BSD-3-Clause

#ifndef RAWFORMATS_H
#define RAWFORMATS_H

#include <algorithm>
#include <array>
#include <string_view>

namespace owl::media::formats {

/**
 * The cameras' extensions, lower case: what RawPlugin claims (raw.json's
 * keys), and FileIcons' RAW icon. In order, for binary_search.
 */
inline constexpr std::array<std::string_view, 25> kRawFormats{
    "3fr", "arw", "cr2", "cr3", "crw", "dcr", "dng", "erf", "iiq",
    "kdc", "mef", "mos", "mrw", "nef", "nrw", "orf", "pef", "raf",
    "raw", "rw2", "rwl", "sr2", "srf", "srw", "x3f"};
static_assert(std::ranges::is_sorted(kRawFormats));

}  // namespace owl::media::formats

#endif  // RAWFORMATS_H
