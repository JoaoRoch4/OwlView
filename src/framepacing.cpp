// SPDX-License-Identifier: BSD-3-Clause

#include "framepacing.h"

namespace framepacing {

qint64 frameBudgetNs(double /*refresh_hz*/) { return 0; }

double refreshRateFor(double /*fps*/, const QList<double>& /*rates*/) {
  return 0;
}

double screenRateFor(double /*video_fps*/, bool /*video_alone*/,
                     double /*preview_fps*/, const QList<double>& /*rates*/) {
  return 0;
}

}  // namespace framepacing
