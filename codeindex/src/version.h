// SPDX-License-Identifier: BSD-3-Clause

#ifndef CODEINDEX_VERSION_H
#define CODEINDEX_VERSION_H

#include <string>

namespace codeindex {

/**
 * The program's name, its version and the Clang it was built with, as
 * `codeindex --version` prints them: `codeindex 0.1.0 (clang 22.1.8)`.
 */
std::string version();

}  // namespace codeindex

#endif  // CODEINDEX_VERSION_H
