// SPDX-License-Identifier: BSD-3-Clause

#include "playlistmodel.h"

#include <QCollator>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QMimeType>
#include <QRandomGenerator>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <algorithm>
#include <utility>

PlaylistModel::PlaylistModel(QObject* parent) : QAbstractListModel(parent) {
  connect(&thumbnailer_, &Thumbnailer::ready, this,
          &PlaylistModel::thumbnailReady);
  settings_.beginGroup("session");
  const QVariantList saved = settings_.value("playlist").toList();
  for (const QVariant& item : saved) {
    const QVariantMap map = item.toMap();
    entries_.append(entryFor(QUrl(map.value("source").toString()),
                             map.value("duration", -1).toLongLong(),
                             map.value("title").toString()));
  }
  current_ =
      entries_.isEmpty()
          ? -1
          : qBound(0, settings_.value("current", 0).toInt(), count() - 1);
}

int PlaylistModel::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : count();
}

QVariant PlaylistModel::data(const QModelIndex& index, int role) const {
  if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
  const Entry& entry = entries_.at(index.row());
  switch (role) {
    case kSourceRole:
      return entry.source;
    case kNameRole:
      return entry.title.isEmpty() ? entry.name : entry.title;
    case kIsMovieRole:
      return entry.movie;
    case kThumbnailRole:
      return entry.thumbnail;
    case kDurationRole:
      return entry.duration_ms;
    default:
      return {};
  }
}

QHash<int, QByteArray> PlaylistModel::roleNames() const {
  return {{kSourceRole, "source"},
          {kNameRole, "name"},
          {kIsMovieRole, "isMovie"},
          {kThumbnailRole, "thumbnail"},
          {kDurationRole, "duration"}};
}

void PlaylistModel::setCurrentIndex(int index) {
  if (index < -1 || index >= count() || index == current_) return;
  current_ = index;
  emit currentIndexChanged();
  save();
}

int PlaylistModel::append(const QList<QUrl>& sources) {
  if (sources.isEmpty()) return -1;
  const int first = count();
  beginInsertRows(QModelIndex(), first, first + sources.size() - 1);
  for (const QUrl& source : sources) entries_.append(entryFor(source));
  endInsertRows();
  emit countChanged();
  save();
  return first;
}

int PlaylistModel::insertAfterCurrent(const QUrl& source) {
  const int index = current_ + 1;
  beginInsertRows(QModelIndex(), index, index);
  entries_.insert(index, entryFor(source));
  endInsertRows();
  emit countChanged();
  save();
  return index;
}

void PlaylistModel::remove(int index) {
  if (index < 0 || index >= count()) return;
  beginRemoveRows(QModelIndex(), index, index);
  entries_.removeAt(index);
  endRemoveRows();
  emit countChanged();
  if (index < current_) {
    --current_;
    emit currentIndexChanged();
  } else if (index == current_) {
    current_ = entries_.isEmpty() ? -1 : qMin(index, count() - 1);
    emit currentIndexChanged();
    emit currentRemoved();
  }
  save();
}

void PlaylistModel::clear() {
  if (entries_.isEmpty()) return;
  beginRemoveRows(QModelIndex(), 0, count() - 1);
  entries_.clear();
  endRemoveRows();
  emit countChanged();
  current_ = -1;
  emit currentIndexChanged();
  emit currentRemoved();
  save();
}

void PlaylistModel::sort(SortKey key, bool ascending) {
  if (count() < 2) return;
  // Names in natural order ("ep2" before "ep10"), as the folder listing; a
  // link's title stands for its name. Unknown lengths go last either way.
  QCollator collator;
  collator.setNumericMode(true);
  collator.setCaseSensitivity(Qt::CaseInsensitive);
  const auto name = [](const Entry& entry) {
    return entry.title.isEmpty() ? entry.name : entry.title;
  };
  const auto before = [&](const Entry& a, const Entry& b) {
    if (key == ByDuration) {
      if ((a.duration_ms < 0) != (b.duration_ms < 0)) return b.duration_ms < 0;
      return ascending ? a.duration_ms < b.duration_ms
                       : a.duration_ms > b.duration_ms;
    }
    const int order = collator.compare(name(a), name(b));
    return ascending ? order < 0 : order > 0;
  };
  const QUrl current = current_ >= 0 ? entries_.at(current_).source : QUrl();
  beginResetModel();
  std::stable_sort(entries_.begin(), entries_.end(), before);
  endResetModel();
  if (current_ >= 0) {
    const auto it = std::find_if(
        entries_.cbegin(), entries_.cend(),
        [&](const Entry& entry) { return entry.source == current; });
    current_ = int(it - entries_.cbegin());
    emit currentIndexChanged();
  }
  save();
}

void PlaylistModel::move(int from, int to) {
  if (from < 0 || from >= count() || to < 0 || to >= count() || from == to) {
    return;
  }
  // beginMoveRows wants the row the entry lands in front of.
  beginMoveRows(QModelIndex(), from, from, QModelIndex(),
                to > from ? to + 1 : to);
  entries_.move(from, to);
  endMoveRows();
  const int was = current_;
  if (current_ == from) {
    current_ = to;
  } else if (from < current_ && current_ <= to) {
    --current_;
  } else if (to <= current_ && current_ < from) {
    ++current_;
  }
  if (current_ != was) emit currentIndexChanged();
  save();
}

QUrl PlaylistModel::source(int index) const {
  return index >= 0 && index < count() ? entries_.at(index).source : QUrl();
}

int PlaylistModel::nextIndex() const {
  if (entries_.isEmpty()) return -1;
  if (shuffle_) return randomOther();
  if (current_ + 1 < count()) return current_ + 1;
  return loop_ ? 0 : -1;
}

int PlaylistModel::previousIndex() const {
  if (entries_.isEmpty()) return -1;
  if (shuffle_) return randomOther();
  if (current_ > 0) return current_ - 1;
  return loop_ ? count() - 1 : -1;
}

bool PlaylistModel::contains(const QUrl& source) const {
  for (const Entry& entry : entries_) {
    if (entry.source == source) return true;
  }
  return false;
}

QString PlaylistModel::nameOf(const QUrl& source) {
  // A content:// URI ends in an encoded document id, such as
  // "primary%3AMovies%2Fclip.mp4": decoded, its last segment is the name.
  const QString path =
      QUrl::fromPercentEncoding(source.path(QUrl::FullyEncoded).toUtf8());
  const QString name = QFileInfo(path).fileName();
  return name.isEmpty() ? source.toString() : name;
}

PlaylistModel::Entry PlaylistModel::entryFor(const QUrl& source,
                                             qint64 duration_ms,
                                             const QString& title) {
  const QString name = nameOf(source);
  const QMimeType type =
      QMimeDatabase().mimeTypeForFile(name, QMimeDatabase::MatchExtension);

  Entry entry{
      source, name,        !type.name().startsWith(QLatin1String("audio/")),
      QUrl(), duration_ms, title};
  const QString thumbnail = Thumbnailer::fileFor(source);
  if (QFileInfo::exists(thumbnail)) {
    entry.thumbnail = QUrl::fromLocalFile(thumbnail);
  }
  if (entry.thumbnail.isEmpty() || entry.duration_ms < 0) {
    thumbnailer_.request(source);
  }
  return entry;
}

void PlaylistModel::describe(const QUrl& source, const QString& title,
                             qint64 duration_ms) {
  for (int row = 0; row < count(); ++row) {
    Entry& entry = entries_[row];
    if (entry.source != source) continue;
    if (!title.isEmpty()) entry.title = title;
    if (duration_ms >= 0) entry.duration_ms = duration_ms;
    emit dataChanged(index(row), index(row), {kNameRole, kDurationRole});
  }
  save();
}

void PlaylistModel::thumbnailReady(const QUrl& source, const QString& file,
                                   qint64 duration_ms) {
  const QUrl thumbnail = file.isEmpty() ? QUrl() : QUrl::fromLocalFile(file);
  for (int row = 0; row < count(); ++row) {
    Entry& entry = entries_[row];
    if (entry.source != source) continue;
    if (!thumbnail.isEmpty()) entry.thumbnail = thumbnail;
    if (duration_ms >= 0) entry.duration_ms = duration_ms;
    emit dataChanged(index(row), index(row), {kThumbnailRole, kDurationRole});
  }
  save();
}

int PlaylistModel::randomOther() const {
  if (count() < 2) return current_ < 0 ? 0 : current_;
  int index = current_;
  while (index == current_) {
    index = static_cast<int>(QRandomGenerator::global()->bounded(count()));
  }
  return index;
}

void PlaylistModel::save() {
  QVariantList list;
  list.reserve(count());
  for (const Entry& entry : std::as_const(entries_)) {
    list.append(QVariantMap{
        {"source", entry.source.toString(QUrl::FullyEncoded)},
        {"duration", entry.duration_ms},
        {"title", entry.title},
    });
  }
  settings_.setValue("playlist", list);
  settings_.setValue("current", current_);
  settings_.sync();
}
