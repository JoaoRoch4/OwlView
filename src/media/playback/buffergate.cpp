// SPDX-License-Identifier: BSD-3-Clause

#include "buffergate.h"

#include <algorithm>

namespace owl::media::playback {

qint64 BufferGate::wanted(const Look& look) const {
  const double rate = std::max(look.rate, 0.1);
  // While the rest plays, pace/rate of it comes: the difference has to be
  // there already.
  const double missing = std::max(0.0, 1.0 - look.pace / rate);
  const auto to_the_end =
      static_cast<qint64>(static_cast<double>(look.left_ms) * missing);
  const auto least = static_cast<qint64>(kLeastMs * std::max(rate, 1.0));
  const auto most =
      static_cast<qint64>(static_cast<double>(most_ms_) * std::max(rate, 1.0));
  return std::min(look.left_ms, std::clamp(to_the_end + least, least, most));
}

bool BufferGate::enough(const Look& look) const {
  return look.ahead_ms >= wanted(look);
}

bool BufferGate::dry(const Look& look) {
  if (look.ahead_ms >= look.left_ms) return false;  // The rest is all there.
  return static_cast<double>(look.ahead_ms) <
         static_cast<double>(kDryMs) * std::max(look.rate, 1.0);
}

}  // namespace owl::media::playback
