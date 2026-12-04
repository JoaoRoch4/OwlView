// SPDX-License-Identifier: BSD-3-Clause

#include "playlistlibrary.h"

#include <QByteArray>
#include <QFile>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QString>
#include <QVariant>
#include <algorithm>
#include <optional>
#include <rfl/json.hpp>
#include <utility>

#include "playlistdata.h"
#include "thumbservice.h"

namespace owl::library::playlist {

namespace {

std::optional<SavedLibrary> readLibrary(const QByteArray& json) {
  // Fields a later version adds are no reason to lose the lists.
  auto read =
      rfl::json::read<SavedLibrary, rfl::DefaultIfMissing>(json.toStdString());
  if (!read) return std::nullopt;
  return std::move(*read);
}

}  // namespace

PlaylistLibrary::PlaylistLibrary(QObject* parent)
    : QAbstractListModel(parent), state_(QStringLiteral("playlists.json")) {
  touch_timer_.setSingleShot(true);
  touch_timer_.setInterval(0);
  connect(&touch_timer_, &QTimer::timeout, this,
          &PlaylistLibrary::flushTouched);

  // The single playlist of before 2026-10-24.
  owl::core::StateFile old(QStringLiteral("playlist.json"));
  std::optional<SavedLibrary> saved;
  if (state_.exists()) {
    saved = readLibrary(state_.load());
    if (!saved) state_.setAside();
  }
  bool migrated = false;
  if (!saved && old.exists()) {
    auto read = rfl::json::read<SavedPlaylist, rfl::DefaultIfMissing>(
        old.load().toStdString());
    if (read) {
      saved.emplace();
      saved->playlists.push_back(std::move(*read));
      migrated = true;
    } else {
      old.setAside();
    }
  }
  if (!saved) saved.emplace();
  if (saved->playlists.empty()) saved->playlists.emplace_back();

  for (const SavedPlaylist& playlist : saved->playlists) {
    auto* model = new PlaylistModel(this);
    model->restore(playlist);
    if (model->title().isEmpty()) {
      const QSignalBlocker quiet(model);  // Not a change to save.
      model->setTitle(freeName());
    }
    adopt(model);
  }
  shown_ = qBound(0, saved->shown, count() - 1);
  playing_ = saved->playing < 0 ? -1 : qBound(0, saved->playing, count() - 1);

  // A copy on the GUI thread; the JSON is made on the writing thread.
  state_.setSnapshot([this] {
    return owl::core::StateFile::Serializer([state = savedState()] {
      return QByteArray::fromStdString(rfl::json::write(state));
    });
  });

  if (migrated) {
    state_.markDirty();
    state_.flushAndWait();  // Once, on the first run of this version.
  }
  // The old file goes only once the new one reads back, so a migration cut
  // short (or a write that failed) is tried again at the next start.
  if (old.exists() && readLibrary(state_.load())) {
    QFile::remove(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
        QStringLiteral("/playlist.json"));
  }
}

SavedLibrary PlaylistLibrary::savedState() const {
  SavedLibrary state;
  state.shown = shown_;
  state.playing = playing_;
  state.playlists.reserve(static_cast<size_t>(models_.size()));
  for (const PlaylistModel* model : std::as_const(models_)) {
    state.playlists.push_back(model->snapshot());
  }
  return state;
}

int PlaylistLibrary::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : count();
}

QVariant PlaylistLibrary::data(const QModelIndex& index, int role) const {
  if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
  const PlaylistModel* model = models_.at(index.row());
  switch (role) {
    case kNameRole:
      return model->title();
    case kCountRole:
      return model->count();
    case kDurationRole:
      return model->knownDurationMs();
    case kCoverRole:
      return model->count() > 0
                 ? owl::media::thumbs::ThumbService::imageUrl(model->source(0))
                 : QUrl();
    case kIsPlayingRole:
      return index.row() == playing_;
    default:
      return {};
  }
}

QHash<int, QByteArray> PlaylistLibrary::roleNames() const {
  return {{kNameRole, "name"},
          {kCountRole, "count"},
          {kDurationRole, "durationMs"},
          {kCoverRole, "cover"},
          {kIsPlayingRole, "isPlaying"}};
}

PlaylistModel* PlaylistLibrary::at(int row) const {
  return row >= 0 && row < count() ? models_.at(row) : nullptr;
}

bool PlaylistLibrary::holds(int row, const QUrl& path) const {
  const PlaylistModel* playlist = at(row);
  return playlist && playlist->holds(path);
}

int PlaylistLibrary::create() {
  auto* model = new PlaylistModel(this);
  {
    const QSignalBlocker quiet(model);  // Not connected yet anyway.
    model->setTitle(freeName());
  }
  const int row = count();
  beginInsertRows(QModelIndex(), row, row);
  adopt(model);
  endInsertRows();
  emit countChanged();
  state_.markDirty();
  return row;
}

bool PlaylistLibrary::close(int row) {
  if (row < 0 || row >= count() || count() == 1) return false;
  PlaylistModel* model = models_.at(row);
  beginRemoveRows(QModelIndex(), row, row);
  models_.removeAt(row);
  endRemoveRows();
  model->disconnect(this);
  touched_.remove(model);
  emit countChanged();

  if (row == playing_) {
    playing_ = -1;
    emit playingChanged();
    emit playingIndexChanged();
  } else if (row < playing_) {
    --playing_;
    emit playingIndexChanged();
  }
  if (row == shown_) {
    shown_ = qMin(row, count() - 1);
    emit shownChanged();
    emit shownIndexChanged();
  } else if (row < shown_) {
    --shown_;
    emit shownIndexChanged();
  }
  // QML may still hold it for the rest of this event (the tab's ✕ handler).
  model->deleteLater();
  state_.markDirty();
  emit entriesRemoved();
  return true;
}

bool PlaylistLibrary::rename(int row, const QString& name) {
  const QString title = name.trimmed();
  if (row < 0 || row >= count() || title.isEmpty()) return false;
  models_.at(row)->setTitle(title);  // Saved, and the row's name follows.
  return true;
}

void PlaylistLibrary::show(int row) {
  if (row < 0 || row >= count() || row == shown_) return;
  shown_ = row;
  emit shownChanged();
  emit shownIndexChanged();
  state_.markDirty();
}

void PlaylistLibrary::setPlaying(int row) {
  if (row < -1 || row >= count() || row == playing_) return;
  const int was = playing_;
  playing_ = row;
  for (const int changed : {was, row}) {
    if (changed >= 0) {
      emit dataChanged(index(changed), index(changed), {kIsPlayingRole});
    }
  }
  emit playingChanged();
  emit playingIndexChanged();
  state_.markDirty();
}

PlaylistLibrary::Place PlaylistLibrary::locate(const QUrl& source) const {
  QList<int> order{playing_, shown_};
  for (int row = 0; row < count(); ++row) order.append(row);
  for (const int playlist : std::as_const(order)) {
    const PlaylistModel* model = at(playlist);
    const int row = model ? model->indexOf(source) : -1;
    if (row >= 0) return {playlist, row};
  }
  return {};
}

bool PlaylistLibrary::containsAnywhere(const QUrl& source) const {
  return std::ranges::any_of(models_, [&source](const PlaylistModel* model) {
    return model->contains(source);
  });
}

QSet<QUrl> PlaylistLibrary::allSources() const {
  QSet<QUrl> sources;
  for (const PlaylistModel* model : std::as_const(models_)) {
    for (int row = 0; row < model->count(); ++row) {
      sources.insert(model->source(row));
    }
  }
  return sources;
}

void PlaylistLibrary::relocateAll(const QUrl& from, const QUrl& to) {
  for (PlaylistModel* model : std::as_const(models_)) {
    model->relocate(from, to);
  }
}

void PlaylistLibrary::removeAll(const QUrl& url) {
  for (PlaylistModel* model : std::as_const(models_)) model->removeAt(url);
}

void PlaylistLibrary::adopt(PlaylistModel* model) {
  models_.append(model);
  connect(model, &PlaylistModel::changed, this, [this, model] {
    state_.markDirty();
    touched(model);
  });
  // Not changed(): where the drawer's list stands isn't worth a new tab.
  connect(model, &PlaylistModel::viewTopChanged, this,
          [this] { state_.markDirty(); });
  connect(model, &QAbstractItemModel::rowsRemoved, this,
          &PlaylistLibrary::entriesRemoved);
}

QString PlaylistLibrary::freeName() const {
  for (int n = 1;; ++n) {
    const QString name = tr("Playlist %1").arg(n);
    const bool taken = std::ranges::any_of(
        models_,
        [&name](const PlaylistModel* model) { return model->title() == name; });
    if (!taken) return name;
  }
}

void PlaylistLibrary::touched(PlaylistModel* model) {
  touched_.insert(model);
  if (!touch_timer_.isActive()) touch_timer_.start();
}

void PlaylistLibrary::flushTouched() {
  for (PlaylistModel* model : std::as_const(touched_)) {
    const int row = static_cast<int>(models_.indexOf(model));
    if (row < 0) continue;
    emit dataChanged(index(row), index(row),
                     {kNameRole, kCountRole, kDurationRole, kCoverRole});
  }
  touched_.clear();
}

}  // namespace owl::library::playlist

#include "moc_playlistlibrary.cpp"  // IWYU pragma: keep
