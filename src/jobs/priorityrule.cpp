// SPDX-License-Identifier: BSD-3-Clause
#include "jobs/priorityrule.h"

namespace owl::jobs {

qint64 freeBytes(const RushSample& /*s*/) { return 0; }

Verdict mayOpen(const RushSample& /*s*/, PythonKind /*kind*/) {
  return Verdict::kWaitCap;
}

}  // namespace owl::jobs
