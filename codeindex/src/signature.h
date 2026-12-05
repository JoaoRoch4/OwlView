// SPDX-License-Identifier: BSD-3-Clause

#ifndef CODEINDEX_SIGNATURE_H
#define CODEINDEX_SIGNATURE_H

#include <string>

namespace clang {
class NamedDecl;
struct PrintingPolicy;
}  // namespace clang

namespace codeindex {

/**
 * A declaration as a reader would write it, without a body: `void glow(int
 * ms) const`, `class Lamp : public QObject`, `int level_`, `enum class X :
 * int`, `using X = int`. The types are printed with `policy`.
 */
std::string signatureOf(const clang::NamedDecl& decl,
                        const clang::PrintingPolicy& policy);

}  // namespace codeindex

#endif  // CODEINDEX_SIGNATURE_H
