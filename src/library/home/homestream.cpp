// SPDX-License-Identifier: BSD-3-Clause

#include "homestream.h"

#include <QVariant>
#include <algorithm>

#include "mediakind.h"

namespace owl::library::home {

namespace {

/** What tells two entries apart, for a list given again. */
QUrl keyOf(const HomeItem& item) { return item.source; }
QUrl keyOf(const HomeFolder& folder) { return folder.url; }

}  // namespace

HomeStream::HomeStream(QObject* parent) : QAbstractListModel(parent) {}

int HomeStream::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : shown_;
}

QVariant HomeStream::data(const QModelIndex& index, int role) const {
  if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
  const int row = index.row();
  if (role == kItemRole && row < items_.size()) {
    return QVariant::fromValue(items_.at(row));
  }
  // The shape alone, as a drawer's list has it: what MasonryLayout reads.
  if (role == kAspectRole && row < items_.size()) {
    return items_.at(row).aspect;
  }
  if (role == kFolderRole && row < folders_.size()) {
    return QVariant::fromValue(folders_.at(row));
  }
  return {};
}

QHash<int, QByteArray> HomeStream::roleNames() const {
  return {
      {kItemRole, "item"}, {kFolderRole, "folder"}, {kAspectRole, "aspect"}};
}

int HomeStream::total() const {
  return static_cast<int>(std::max(items_.size(), folders_.size()));
}

template <typename T>
void HomeStream::replace(QList<T>& held, const QList<T>& next) {
  const bool same_order = std::ranges::equal(
      held, next, [](const T& a, const T& b) { return keyOf(a) == keyOf(b); });
  const int total_before = total();
  if (same_order) {
    // The same entries: only those that changed, the view keeps its place.
    for (int row = 0; row < held.size(); ++row) {
      if (held.at(row) == next.at(row)) continue;
      held[row] = next.at(row);
      if (row < shown_) emit dataChanged(index(row), index(row));
    }
    return;
  }
  beginResetModel();
  held = next;
  shown_ = std::min(kPage, total());
  endResetModel();
  emit countChanged();
  if (total() != total_before) emit totalChanged();
}

void HomeStream::setItems(const QList<HomeItem>& items) {
  replace(items_, items);
}

void HomeStream::setFolders(const QList<HomeFolder>& folders) {
  replace(folders_, folders);
}

void HomeStream::updateItems(const QSet<QUrl>& sources,
                             HomeItem (*change)(const HomeItem&)) {
  if (sources.isEmpty()) return;
  for (int row = 0; row < items_.size(); ++row) {
    if (!sources.contains(items_.at(row).source)) continue;
    HomeItem next = change(items_.at(row));
    if (next == items_.at(row)) continue;
    items_[row] = std::move(next);
    if (row < shown_) emit dataChanged(index(row), index(row));
  }
}

QList<QUrl> HomeStream::shownSources() const {
  QList<QUrl> sources;
  sources.reserve(shown_);
  for (int row = 0; row < shown_; ++row) {
    sources.append(row < items_.size() ? keyOf(items_.at(row))
                                       : keyOf(folders_.at(row)));
  }
  return sources;
}

QList<QUrl> HomeStream::allSources() const {
  QList<QUrl> sources;
  sources.reserve(items_.size());
  for (const HomeItem& item : items_) sources.append(keyOf(item));
  return sources;
}

QList<QUrl> HomeStream::viewableSources() const {
  QList<QUrl> sources = allSources();
  sources.removeIf([](const QUrl& source) {
    const auto kind = owl::media::formats::mediaKindOf(source.fileName());
    return kind != owl::media::formats::MediaKind::kImage &&
           kind != owl::media::formats::MediaKind::kVideo;
  });
  return sources;
}

void HomeStream::more() {
  const int next = std::min(shown_ + kPage, total());
  if (next <= shown_) return;
  beginInsertRows(QModelIndex(), shown_, next - 1);
  shown_ = next;
  endInsertRows();
  emit countChanged();
}

}  // namespace owl::library::home

#include "moc_homestream.cpp"  // IWYU pragma: keep
