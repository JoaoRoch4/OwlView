// SPDX-License-Identifier: BSD-3-Clause

#ifndef RESOLUTIONNAME_H
#define RESOLUTIONNAME_H

#include <QString>
#include <algorithm>
#include <cstdint>

namespace owl::media::formats {

/**
 * A video's size as people say it, by its shorter side: 8K, 4K, 1080p (a
 * vertical 1080 × 1920 too). Empty while a side is unknown.
 */
inline QString resolutionName(std::int64_t width, std::int64_t height) {
  const std::int64_t lines = std::min(width, height);
  if (lines <= 0) return {};
  if (lines >= 4320) return QStringLiteral("8K");
  if (lines >= 2160) return QStringLiteral("4K");
  return QStringLiteral("%1p").arg(lines);
}

}  // namespace owl::media::formats

#endif  // RESOLUTIONNAME_H
