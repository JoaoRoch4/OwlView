// SPDX-License-Identifier: BSD-3-Clause

#include "playlistsearch.h"

PlaylistSearch::PlaylistSearch(QObject* parent)
    : QSortFilterProxyModel(parent) {}

void PlaylistSearch::setPlaylist(PlaylistModel* playlist) {
  if (playlist == playlist_) return;
  playlist_ = playlist;
  setSourceModel(playlist);
  emit playlistChanged();
}

void PlaylistSearch::setText(const QString& text) {
  const QString trimmed = text.trimmed();
  if (trimmed == text_) return;
  beginFilterChange();
  text_ = trimmed;
  endFilterChange(QSortFilterProxyModel::Direction::Rows);
  emit textChanged();
}

QVariant PlaylistSearch::data(const QModelIndex& index, int role) const {
  if (role == kPlaylistRowRole) return mapToSource(index).row();
  return QSortFilterProxyModel::data(index, role);
}

QHash<int, QByteArray> PlaylistSearch::roleNames() const {
  QHash<int, QByteArray> names = QSortFilterProxyModel::roleNames();
  names.insert(kPlaylistRowRole, "playlistRow");
  return names;
}

bool PlaylistSearch::filterAcceptsRow(int source_row,
                                      const QModelIndex& source_parent) const {
  if (text_.isEmpty() || !playlist_) return true;
  return playlist_->index(source_row, 0, source_parent)
      .data(PlaylistModel::kNameRole)
      .toString()
      .contains(text_, Qt::CaseInsensitive);
}

#include "moc_playlistsearch.cpp"  // IWYU pragma: keep
