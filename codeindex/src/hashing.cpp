// SPDX-License-Identifier: BSD-3-Clause

#include "hashing.h"

#include <xxhash.h>

#include <array>
#include <cstddef>
#include <format>
#include <fstream>
#include <memory>

namespace codeindex {

std::string hashFile(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) {
    return {};
  }
  const std::unique_ptr<XXH3_state_t, decltype(&XXH3_freeState)> state(
      XXH3_createState(), &XXH3_freeState);
  if (!state || XXH3_128bits_reset(state.get()) != XXH_OK) {
    return {};
  }
  std::array<char, 64 * 1024> buffer{};
  while (in.read(buffer.data(), buffer.size()) || in.gcount() > 0) {
    XXH3_128bits_update(state.get(), buffer.data(),
                        static_cast<std::size_t>(in.gcount()));
  }
  if (in.bad()) {
    return {};
  }
  XXH128_canonical_t canonical{};
  XXH128_canonicalFromHash(&canonical, XXH3_128bits_digest(state.get()));
  std::string hex;
  hex.reserve(2 * sizeof canonical.digest);
  for (const unsigned char byte : canonical.digest) {
    hex += std::format("{:02x}", byte);
  }
  return hex;
}

}  // namespace codeindex
