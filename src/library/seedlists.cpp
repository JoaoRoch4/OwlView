// SPDX-License-Identifier: BSD-3-Clause

#include "seedlists.h"

#include <QSet>
#include <QUrl>
#include <algorithm>
#include <utility>

#include "historylist.h"
#include "mediaentry.h"

namespace owl::library {

Seeds seedsFrom(const owl::library::playlist::SavedLibrary& library,
                const std::function<qint64(const QString& key)>& noted_at) {
  QList<SavedSeen> all;
  QSet<QString> seen;
  for (const owl::library::playlist::SavedPlaylist& playlist :
       library.playlists) {
    for (const owl::library::playlist::SavedEntry& entry : playlist.entries) {
      const QString key = owl::library::database::sources::keyOf(
          QUrl(QString::fromStdString(entry.source)));
      if (seen.contains(key)) continue;
      seen.insert(key);
      SavedSeen item;
      item.source = entry.source;
      item.seen_at = noted_at ? noted_at(key) : 0;
      item.title = entry.title;
      item.duration = entry.duration;
      item.aspect = entry.aspect;
      all.append(std::move(item));
    }
  }
  // Known times first, the newest on top; the rest as the tabs had them.
  std::ranges::stable_sort(all, [](const SavedSeen& a, const SavedSeen& b) {
    if ((a.seen_at > 0) != (b.seen_at > 0)) return a.seen_at > 0;
    return a.seen_at > b.seen_at;
  });
  Seeds seeds;
  for (const SavedSeen& item : std::as_const(all)) {
    if (owl::library::database::sources::isLink(
            QUrl(QString::fromStdString(item.source)))) {
      seeds.online.append(item);
    }
    if (seeds.history.size() < HistoryList::kLimit) seeds.history.append(item);
  }
  return seeds;
}

}  // namespace owl::library
