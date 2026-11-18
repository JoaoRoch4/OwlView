// SPDX-License-Identifier: BSD-3-Clause

#include "filefetch.h"

namespace filefetch {

Result fetch(const QUrl& url, const QString& part_path, const QUrl& referer,
             const ProgressHandler& progress) {
  Q_UNUSED(url)
  Q_UNUSED(part_path)
  Q_UNUSED(referer)
  Q_UNUSED(progress)
  return {};
}

}  // namespace filefetch
