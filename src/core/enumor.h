// SPDX-License-Identifier: BSD-3-Clause

#ifndef ENUMOR_H
#define ENUMOR_H

#include <QMetaEnum>
#include <type_traits>

namespace owl::core {

/**
 * value as the Q_ENUM E when it is one of E's values, else fallback: a number
 * read back from QSettings or a JSON file may come from another version, or
 * a damaged file, and a value outside the enum falls through every switch.
 */
template <typename E>
  requires std::is_enum_v<E>
E enumOr(int value, E fallback) {
  return QMetaEnum::fromType<E>().valueToKey(value) != nullptr
             ? static_cast<E>(value)
             : fallback;
}

}  // namespace owl::core

#endif  // ENUMOR_H
