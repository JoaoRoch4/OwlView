// SPDX-License-Identifier: BSD-3-Clause

#include "version.h"

#include <llvm/Config/llvm-config.h>

#include <format>
#include <string>

namespace codeindex {

std::string version() {
  return std::format("codeindex {} (clang {})", CODEINDEX_VERSION,
                     LLVM_VERSION_STRING);
}

}  // namespace codeindex
