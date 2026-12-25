// SPDX-License-Identifier: BSD-3-Clause

#ifndef BYTES_H
#define BYTES_H

#include <emscripten/val.h>

#include <QByteArray>
#include <algorithm>
#include <cstdint>
#include <vector>

namespace owl::shell {

/** A Uint8Array of the page's, copied. */
inline QByteArray bytesOf(const emscripten::val& array) {
  const std::vector<uint8_t> bytes = emscripten::vecFromJSArray<uint8_t>(array);
  QByteArray made(static_cast<qsizetype>(bytes.size()), Qt::Uninitialized);
  std::ranges::copy(bytes, made.begin());
  return made;
}

}  // namespace owl::shell

#endif  // BYTES_H
