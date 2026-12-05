// SPDX-License-Identifier: BSD-3-Clause

// What says a file changed since the index read it.

#ifndef CODEINDEX_HASHING_H
#define CODEINDEX_HASHING_H

#include <filesystem>
#include <string>

namespace codeindex {

/**
 * The file's XXH3-128 as 32 lowercase hex digits, or empty when it doesn't
 * exist or can't be read.
 */
std::string hashFile(const std::filesystem::path& file);

}  // namespace codeindex

#endif  // CODEINDEX_HASHING_H
