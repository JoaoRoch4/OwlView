// SPDX-License-Identifier: BSD-3-Clause

#include "entryorder.h"

#include <QDateTime>
#include <QFileInfo>
#include <QLatin1String>

#include "owl/external/qt/core/naturalorder.h"

namespace owl::library {

namespace qcore = owl::external::qt::core;

FileFacts fileFacts(const QUrl& source) {
  FileFacts facts;
  if (!source.isLocalFile()) return facts;
  const QFileInfo file(source.toLocalFile());
  if (file.exists()) {
    facts.size = file.size();
    facts.modified = file.lastModified().toMSecsSinceEpoch();
  }
  facts.folder = file.absolutePath();
  return facts;
}

bool needsFile(MediaList::SortKey key) {
  return key == MediaList::ByDate || key == MediaList::BySize ||
         key == MediaList::ByFolder;
}

OrderFacts orderFacts(const QUrl& source, const QString& name,
                      qint64 duration_ms, owl::media::formats::MediaKind kind,
                      MediaList::SortKey key) {
  OrderFacts facts;
  facts.name = name;
  facts.duration_ms = duration_ms;
  if (needsFile(key)) {
    const FileFacts file = fileFacts(source);
    facts.size = file.size;
    facts.modified = file.modified;
    facts.folder = file.folder;
  }
  switch (kind) {
    case owl::media::formats::MediaKind::kVideo:
      facts.type = 0;
      break;
    case owl::media::formats::MediaKind::kAudio:
      facts.type = 1;
      break;
    case owl::media::formats::MediaKind::kImage:
      facts.type = 2;
      break;
    case owl::media::formats::MediaKind::kNone:
      facts.type = source.scheme().startsWith(QLatin1String("http")) ? 3 : 4;
      break;
  }
  return facts;
}

bool comesBefore(const OrderFacts& a, const OrderFacts& b,
                 MediaList::SortKey key, bool ascending) {
  // Compares known numbers, the unknown (< 0) last; 0 when equal.
  const auto numbers = [ascending](qint64 x, qint64 y) {
    if ((x < 0) != (y < 0)) return x < 0 ? 1 : -1;
    if (x == y) return 0;
    return (x < y) == ascending ? -1 : 1;
  };
  int order = 0;
  switch (key) {
    case MediaList::ByDuration:
      order = numbers(a.duration_ms, b.duration_ms);
      break;
    case MediaList::ByDate:
      order = numbers(a.modified, b.modified);
      break;
    case MediaList::BySize:
      order = numbers(a.size, b.size);
      break;
    case MediaList::ByType:
      order = numbers(a.type, b.type);
      break;
    case MediaList::ByFolder:
      if (a.folder.isEmpty() != b.folder.isEmpty()) {
        return b.folder.isEmpty();  // Links last.
      }
      order = qcore::naturalCompare(a.folder, b.folder);
      if (!ascending) order = -order;
      break;
    case MediaList::ByRandom:
      // Ascending or not, a draw is a draw: smaller first.
      if (a.draw != b.draw) return a.draw < b.draw;
      break;
    case MediaList::ByName:
      break;
  }
  if (order != 0) return order < 0;
  // Then by name, which is also ByName itself.
  const int by_name = qcore::naturalCompare(a.name, b.name);
  return key == MediaList::ByName && !ascending ? by_name > 0 : by_name < 0;
}

}  // namespace owl::library
