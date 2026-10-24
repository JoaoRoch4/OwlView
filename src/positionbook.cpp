// SPDX-License-Identifier: BSD-3-Clause

#include "positionbook.h"

#include <QByteArray>
#include <QSettings>
#include <QVariantMap>
#include <cstdint>
#include <map>
#include <rfl/json.hpp>
#include <string>
#include <utility>

#include "playlistmodel.h"

namespace {

// Positions in the first 3 s or the last 5 s count as the start.
constexpr qint64 kMinPositionMs = 3000;
constexpr qint64 kEndMarginMs = 5000;

// positions.json (reflect-cpp): ms by source.
using SavedPositions = std::map<std::string, int64_t>;

}  // namespace

PositionBook::PositionBook(QObject* parent)
    : QObject(parent), file_(QStringLiteral("positions.json")) {
  bool migrated = false;
  if (file_.exists()) {
    const auto read =
        rfl::json::read<SavedPositions>(file_.load().toStdString());
    if (read) {
      for (const auto& [source, ms] : *read) {
        positions_.insert(QString::fromStdString(source), ms);
      }
    } else {
      file_.setAside();
    }
  } else {
    // Until 2026-10-18 the positions were in QSettings: moved out of them
    // below, once positions.json is on the disk.
    QSettings settings;
    settings.beginGroup("session");
    const QVariantMap saved = settings.value("positions").toMap();
    for (auto it = saved.cbegin(); it != saved.cend(); ++it) {
      positions_.insert(it.key(), it.value().toLongLong());
    }
    migrated = !saved.isEmpty();
  }
  // A copy on the GUI thread; the JSON is made on the writing thread.
  file_.setSnapshot([this] {
    SavedPositions state;
    for (auto it = positions_.cbegin(); it != positions_.cend(); ++it) {
      state.emplace(it.key().toStdString(), it.value());
    }
    return StateFile::Serializer([state = std::move(state)] {
      return QByteArray::fromStdString(rfl::json::write(state));
    });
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
  return source.toString(QUrl::FullyEncoded);
}

QString PositionBook::movedKey(const QString& key, const QString& old_path,
                               const QString& new_path) {
  const QUrl url(key);
  if (!PlaylistModel::isAt(url, old_path)) return key;
  return keyOf(
      QUrl::fromLocalFile(new_path + url.toLocalFile().mid(old_path.size())));
}

void PositionBook::note(const QString& key, qint64 position_ms,
                        qint64 duration_ms) {
  if (key.isEmpty()) return;
  if (position_ms > kMinPositionMs &&
      (duration_ms <= 0 || position_ms < duration_ms - kEndMarginMs)) {
    positions_.insert(key, position_ms);
  } else if (positions_.remove(key) == 0) {
    return;  // Nothing changed.
  }
  file_.markDirty();
}

void PositionBook::move(const QUrl& from, const QUrl& to) {
  const QString old_path = from.toLocalFile();
  const QString new_path = to.toLocalFile();
  QHash<QString, qint64> positions;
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
      positions_.removeIf([&keep](QHash<QString, qint64>::iterator it) {
        return !keep.contains(it.key());
      });
  if (removed > 0) file_.markDirty();
}
