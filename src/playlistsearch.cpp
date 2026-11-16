// SPDX-License-Identifier: BSD-3-Clause

#include "playlistsearch.h"

PlaylistSearch::PlaylistSearch(QObject* parent)
    : QSortFilterProxyModel(parent) {}

void PlaylistSearch::setList(MediaList* list) {
  if (list == list_) return;
  list_ = list;
  setSourceModel(list);
  emit listChanged();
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
  if (role == kListRowRole) return mapToSource(index).row();
  return QSortFilterProxyModel::data(index, role);
}

QHash<int, QByteArray> PlaylistSearch::roleNames() const {
  QHash<int, QByteArray> names = QSortFilterProxyModel::roleNames();
  names.insert(kListRowRole, "listRow");
  return names;
}

bool PlaylistSearch::filterAcceptsRow(int source_row,
                                      const QModelIndex& source_parent) const {
  if (text_.isEmpty() || !list_) return true;
  return list_->index(source_row, 0, source_parent)
      .data(MediaList::kNameRole)
      .toString()
      .contains(text_, Qt::CaseInsensitive);
}

#include "moc_playlistsearch.cpp"  // IWYU pragma: keep
