// SPDX-License-Identifier: BSD-3-Clause

#ifndef PCH_H
#define PCH_H

// Emscripten's libc++ hands out std::array's iterators as classes, where the
// phone's gives plain pointers, which the app's code names (const auto*).
#include <version>
#undef _LIBCPP_ABI_USE_WRAP_ITER_IN_STD_ARRAY

#include <emscripten/val.h>

#include <QtCore/QtCore>
#include <QtGui/QtGui>
#include <QtQml/QtQml>
#include <QtQuick/QtQuick>
#include <algorithm>
#include <array>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#endif  // PCH_H
