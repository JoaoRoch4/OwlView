// SPDX-License-Identifier: BSD-3-Clause
#include "jobs/sitelimits.h"

namespace owl::jobs {

int SiteLimits::limitOf(const QString& /*host*/) const { return 0; }

bool SiteLimits::allows(const QString& /*host*/, int /*openForHost*/) const {
  return false;
}

void SiteLimits::refused(const QString& /*host*/, int /*openForHost*/) {}

void SiteLimits::clear() {}

bool isRefusal(const QString& /*error*/) { return false; }

}  // namespace owl::jobs
