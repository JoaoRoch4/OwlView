// SPDX-License-Identifier: BSD-3-Clause
#include "core/freememory.h"

namespace owl::core {

MemoryNow memoryNow() { return {}; }

qint64 memAvailableFromMeminfo(std::string_view /*meminfo*/) { return -1; }

bool isMemoryLimiterExit(int /*reason*/, const QString& /*description*/) {
  return false;
}

QString lastMemoryLimiterExit() { return "x"; }

}  // namespace owl::core
