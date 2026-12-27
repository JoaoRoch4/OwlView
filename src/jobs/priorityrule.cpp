// SPDX-License-Identifier: BSD-3-Clause
#include "priorityrule.h"

#include <algorithm>
#include <cstddef>

namespace owl::jobs {

qint64 freeBytes(const RushSample &s) {
  const qint64 heaviest = std::ranges::max(s.weight);
  qint64 coming = 0;
  for (std::size_t kind = 0; kind < s.young.size(); ++kind) {
    const qint64 weight = s.weight.at(kind) != 0 ? s.weight.at(kind) : heaviest;
    coming += static_cast<qint64>(s.young.at(kind)) * weight;
  }
  return s.available - s.threshold - kMarginBytes - coming;
}

Verdict mayOpen(const RushSample &s, PythonKind kind) {
  if (s.running[0] + s.running[1] >= kPythonCap)
    return Verdict::kWaitCap;
  const auto k = static_cast<std::size_t>(kind);
  if (s.weight.at(k) == 0) {
    return s.running.at(k) == 0 ? Verdict::kOpen : Verdict::kWaitMeasure;
  }
  return freeBytes(s) >= s.weight.at(k) ? Verdict::kOpen : Verdict::kWaitMemory;
}

} // namespace owl::jobs
