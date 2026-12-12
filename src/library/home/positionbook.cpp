// SPDX-License-Identifier: BSD-3-Clause

#include "positionbook.h"

#include <QByteArray>
#include <QDateTime>
#include <QSettings>
#include <QVariantMap>
#include <algorithm>
#include <cstdint>
#include <map>
#include <rfl/json.hpp>
#include <string>
#include <utility>

#include "mediaentry.h"
#include "statecodec.h"

namespace owl::library::home {

namespace {

/** Positions in the first 3 s or the last 5 s count as the start. */
constexpr qint64 kMinPositionMs = 3000;
constexpr qint64 kEndMarginMs = 5000;

/** positions.json (reflect-cpp), by source; at in s since 1970. */
struct SavedPosition {
  int64_t ms = 0;
  int64_t at = 0;
  int64_t duration_ms = 0;
};
using SavedPositions = std::map<std::string, SavedPosition>;
/** Until 2026-10-24: only the ms. */
using OldPositions = std::map<std::string, int64_t>;

}  // namespace

PositionBook::PositionBook(QObject* parent)
    : QObject(parent),
      now_([] { return QDateTime::currentSecsSinceEpoch(); }),
      file_(QStringLiteral("positions.json")) {
  bool migrated = false;
  if (file_.exists()) {
    // The format of before is only ever in the old positions.json.
    const QByteArray legacy = file_.legacy() ? file_.load() : QByteArray();
    if (const auto read = owl::core::readState<SavedPositions>(file_)) {
      for (const auto& [source, saved] : *read) {
        positions_.insert(QString::fromStdString(source),
                          {saved.ms, saved.at, saved.duration_ms});
      }
    } else if (const auto old =
                   rfl::json::read<OldPositions>(legacy.toStdString());
               !legacy.isEmpty() && old) {
      // The format of before: kept, with no time, and written anew.
      for (const auto& [source, ms] : *old) {
        positions_.insert(QString::fromStdString(source), {ms, 0, 0});
      }
      file_.markDirty();
    }
  } else {
    // Until 2026-10-18 the positions were in QSettings: moved out of them
    // below, once positions.json is on the disk.
    QSettings settings;
    settings.beginGroup("session");
    const QVariantMap saved = settings.value("positions").toMap();
    for (auto it = saved.cbegin(); it != saved.cend(); ++it) {
      positions_.insert(it.key(), {it.value().toLongLong(), 0, 0});
    }
    migrated = !saved.isEmpty();
  }
  // A copy on the GUI thread; the JSON is made on the writing thread.
  file_.setSnapshot([this] {
    SavedPositions state;
    for (auto it = positions_.cbegin(); it != positions_.cend(); ++it) {
      state.emplace(it.key().toStdString(),
                    SavedPosition{it->ms, it->at, it->duration_ms});
    }
    return owl::core::writeState(std::move(state));
  });
  if (migrated) {
    file_.markDirty();
    file_.flushAndWait();  // Once, on the first run of that version.
    QSettings settings;
    settings.beginGroup("session");
    settings.remove("positions");
  }
}

QString PositionBook::keyOf(const QUrl& source) {
  return owl::library::database::sources::keyOf(source);
}

QString PositionBook::movedKey(const QString& key, const QString& old_path,
                               const QString& new_path) {
  const QUrl url(key);
  if (!owl::library::database::sources::isAt(url, old_path)) return key;
  return keyOf(
      QUrl::fromLocalFile(new_path + url.toLocalFile().mid(old_path.size())));
}

void PositionBook::note(const QString& key, qint64 position_ms,
                        qint64 duration_ms) {
  if (key.isEmpty()) return;
  if (position_ms > kMinPositionMs &&
      (duration_ms <= 0 || position_ms < duration_ms - kEndMarginMs)) {
    positions_.insert(
        key, {position_ms, now_(), duration_ms > 0 ? duration_ms : qint64{0}});
  } else if (positions_.remove(key) == 0) {
    return;  // Nothing changed.
  }
  file_.markDirty();
}

void PositionBook::move(const QUrl& from, const QUrl& to) {
  const QString old_path = from.toLocalFile();
  const QString new_path = to.toLocalFile();
  QHash<QString, Entry> positions;
  positions.reserve(positions_.size());
  for (auto it = positions_.cbegin(); it != positions_.cend(); ++it) {
    positions.insert(movedKey(it.key(), old_path, new_path), it.value());
  }
  positions_ = std::move(positions);
  file_.markDirty();
}

void PositionBook::forgetAllBut(const QSet<QUrl>& sources) {
  // The keys once, not every playlist searched for every position.
  QSet<QString> keep;
  keep.reserve(sources.size());
  for (const QUrl& source : sources) keep.insert(keyOf(source));
  const qsizetype removed =
      positions_.removeIf([&keep](QHash<QString, Entry>::iterator it) {
        return !keep.contains(it.key());
      });
  if (removed > 0) file_.markDirty();
}

QList<Resumable> PositionBook::resumable(int limit) const {
  QList<Resumable> all;
  all.reserve(positions_.size());
  for (auto it = positions_.cbegin(); it != positions_.cend(); ++it) {
    all.append({QUrl(it.key()), it->ms, it->at, it->duration_ms});
  }
  // The newest first; the same time by source, so the order is stable.
  std::ranges::sort(all, [](const Resumable& a, const Resumable& b) {
    return a.at != b.at ? a.at > b.at : a.source < b.source;
  });
  if (all.size() > limit) all.resize(std::max(limit, 0));
  return all;
}

}  // namespace owl::library::home

#include "moc_positionbook.cpp"  // IWYU pragma: keep
