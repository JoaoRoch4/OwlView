// SPDX-License-Identifier: BSD-3-Clause

#include "mediaentry.h"

namespace media {

QString nameOf(const QUrl& /*source*/) { return {}; }

bool isAt(const QUrl& /*source*/, const QString& /*path*/) { return false; }

bool isLink(const QUrl& /*source*/) { return false; }

QString keyOf(const QUrl& /*source*/) { return {}; }

Entry entryFor(const QUrl& source, qint64 duration_ms, const QString& title,
               double aspect) {
  return Entry{.source = source,
               .duration_ms = duration_ms,
               .title = title,
               .aspect = aspect};
}

bool learnFacts(Entry& /*entry*/) { return false; }

}  // namespace media
