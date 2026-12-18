// SPDX-License-Identifier: BSD-3-Clause

#include "devicelist.h"

#include <QSet>
#include <algorithm>
#include <utility>

#include "mediaindex.h"
#include "mediakind.h"
#include "thumbservice.h"

namespace owl::library::database {

DeviceList::DeviceList(QObject* parent) : owl::library::MediaList(parent) {
  setIndex(MediaIndex::instance());
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    // A video's length and shape, learnt after it was listed.
    connect(
        thumbs, &owl::media::thumbs::ThumbService::factsChanged, this,
        [this](const QList<QUrl>& sources) {
          const QSet<QUrl> learnt(sources.cbegin(), sources.cend());
          for (int row = 0; row < count(); ++row) {
            sources::Entry& entry = entries_[row];
            if (!learnt.contains(entry.source) || !sources::learnFacts(entry)) {
              continue;
            }
            emit dataChanged(index(row), index(row),
                             {kAspectRole, kDurationRole});
          }
        });
  }
}

void DeviceList::setIndex(MediaIndex* index) {
  disconnect(index_connection_);
  index_ = index;
  if (index_) {
    index_connection_ =
        connect(index_, &MediaIndex::changed, this, &DeviceList::indexChanged);
  }
  indexChanged();
}

int DeviceList::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : count();
}

QVariant DeviceList::data(const QModelIndex& index, int role) const {
  if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
  const sources::Entry& entry = entries_.at(index.row());
  switch (role) {
    case kSourceRole:
      return entry.source;
    case kNameRole:
      return entry.name;
    case kIsMovieRole:
      return entry.movie;
    case kThumbnailRole:
      return owl::media::thumbs::ThumbService::imageUrl(entry.source);
    case kDurationRole:
      return entry.duration_ms;
    case kAspectRole:
      return entry.aspect;
    case kExtRole:
      return entry.ext;
    case kKindRole:
      return static_cast<int>(owl::media::formats::itemKindOf(entry.kind));
    case kIsLinkRole:
      return false;
    default:
      return {};
  }
}

QString DeviceList::title() const { return tr("Device"); }

QUrl DeviceList::source(int row) const {
  return row >= 0 && row < count() ? entries_.at(row).source : QUrl();
}

QString DeviceList::name(int row) const {
  return row >= 0 && row < count() ? entries_.at(row).name : QString();
}

int DeviceList::indexOf(const QUrl& source) const {
  for (int row = 0; row < count(); ++row) {
    if (entries_.at(row).source == source) return row;
  }
  return -1;
}

QList<QUrl> DeviceList::sources() const {
  QList<QUrl> sources;
  sources.reserve(entries_.size());
  for (const sources::Entry& entry : entries_) sources.append(entry.source);
  return sources;
}

int DeviceList::relocate(const QUrl& from, const QUrl& to) {
  // Until the next walk finds it there.
  const QString old_path = from.toLocalFile();
  const QString new_path = to.toLocalFile();
  int moved = 0;
  for (int row = 0; row < count(); ++row) {
    sources::Entry& entry = entries_[row];
    if (!sources::isAt(entry.source, old_path)) continue;
    entry = sources::entryFor(
        QUrl::fromLocalFile(new_path +
                            entry.source.toLocalFile().mid(old_path.size())),
        entry.duration_ms, entry.title, entry.aspect);
    emit dataChanged(index(row), index(row));
    ++moved;
  }
  return moved;
}

void DeviceList::removeAt(const QUrl& url) {
  const QString path = url.toLocalFile();
  for (int row = count() - 1; row >= 0; --row) {
    if (!sources::isAt(entries_.at(row).source, path)) continue;
    beginRemoveRows(QModelIndex(), row, row);
    entries_.removeAt(row);
    endRemoveRows();
    emit countChanged();
  }
}

void DeviceList::indexChanged() {
  // The index lists newest first already. Videos and, since 2026-12-18,
  // pictures (the user: "faz as fotos também aparecerem na playlist
  // dispositivo"); songs stay out, as before.
  QList<QUrl> found;
  if (index_) {
    for (const IndexedMedia& medium : index_->media()) {
      if (medium.kind == owl::media::formats::MediaKind::kVideo ||
          medium.kind == owl::media::formats::MediaKind::kImage) {
        found.append(medium.source);
      }
    }
  }
  // The same videos (every return to the Home walks the folders): the rows
  // stay, and factsChanged keeps their lengths. A reset made every row again
  // on the GUI thread and threw the drawer's list back to its top.
  if (std::ranges::equal(found, entries_, {}, {}, &sources::Entry::source)) {
    return;
  }
  QList<sources::Entry> media;
  media.reserve(found.size());
  for (const QUrl& source : std::as_const(found)) {
    media.append(sources::entryFor(source));
  }
  beginResetModel();
  entries_ = std::move(media);
  endResetModel();
  emit countChanged();
}

}  // namespace owl::library::database

#include "moc_devicelist.cpp"  // IWYU pragma: keep
