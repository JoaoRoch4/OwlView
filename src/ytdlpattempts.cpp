// SPDX-License-Identifier: BSD-3-Clause

#include "ytdlpattempts.h"

namespace ytdlp {

QList<Attempt> attemptsFor(const QUrl& /*url*/) { return {}; }

bool worthRetrying(const QString& /*error*/) { return false; }

QString playerFormat(const QUrl& /*url*/, const Attempt& /*attempt*/) {
  return {};
}

QString outputTemplate(const QUrl& /*link*/) { return {}; }

}  // namespace ytdlp
