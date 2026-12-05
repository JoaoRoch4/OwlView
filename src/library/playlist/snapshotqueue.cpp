// SPDX-License-Identifier: BSD-3-Clause

#include "snapshotqueue.h"

#include <QRandomGenerator>
#include <QSet>
#include <algorithm>
#include <utility>

#include "mediakind.h"
#include "thumbservice.h"

namespace owl::library::playlist {

SnapshotQueue::SnapshotQueue(const QList<QUrl>& sources, int current,
                             QObject* parent)
    : PlayQueue(parent) {
  entries_.reserve(sources.size());
  for (const QUrl& source : sources) {
    entries_.append(owl::library::database::sources::entryFor(source));
  }
  // Not count(): a virtual call in a constructor skips the override.
  current_ = current >= 0 && current < static_cast<int>(entries_.size())
                 ? current
                 : -1;
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    connect(thumbs, &owl::media::thumbs::ThumbService::factsChanged, this,
            &SnapshotQueue::factsChanged);
  }
}

int SnapshotQueue::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : count();
}

QVariant SnapshotQueue::data(const QModelIndex& index, int role) const {
  if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
  const owl::library::database::sources::Entry& entry =
      entries_.at(index.row());
  switch (role) {
    case kSourceRole:
      return entry.source;
    case kNameRole:
      return entry.title.isEmpty() ? entry.name : entry.title;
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
      return owl::library::database::sources::isLink(entry.source);
    default:
      return {};
  }
}

QString SnapshotQueue::title() const { return tr("Up next"); }

QUrl SnapshotQueue::source(int row) const {
  return row >= 0 && row < count() ? entries_.at(row).source : QUrl();
}

QString SnapshotQueue::name(int row) const {
  return data(index(row), kNameRole).toString();
}

int SnapshotQueue::indexOf(const QUrl& source) const {
  for (int row = 0; row < count(); ++row) {
    if (entries_.at(row).source == source) return row;
  }
  return -1;
}

QList<QUrl> SnapshotQueue::sources() const {
  QList<QUrl> sources;
  sources.reserve(entries_.size());
  for (const owl::library::database::sources::Entry& entry : entries_) {
    sources.append(entry.source);
  }
  return sources;
}

int SnapshotQueue::relocate(const QUrl& from, const QUrl& to) {
  const QString old_path = from.toLocalFile();
  const QString new_path = to.toLocalFile();
  int moved = 0;
  for (int row = 0; row < count(); ++row) {
    owl::library::database::sources::Entry& entry = entries_[row];
    if (!owl::library::database::sources::isAt(entry.source, old_path)) {
      continue;
    }
    const QUrl source = QUrl::fromLocalFile(
        new_path + entry.source.toLocalFile().mid(old_path.size()));
    entry = owl::library::database::sources::entryFor(
        source, entry.duration_ms, entry.title, entry.aspect);
    emit dataChanged(index(row), index(row));
    ++moved;
  }
  if (moved > 0) emit changed();
  return moved;
}

void SnapshotQueue::removeAt(const QUrl& url) {
  const QString path = url.toLocalFile();
  for (int row = count() - 1; row >= 0; --row) {
    if (owl::library::database::sources::isAt(entries_.at(row).source, path)) {
      remove(row);
    }
  }
}

void SnapshotQueue::remove(int row) {
  if (row < 0 || row >= count()) return;
  beginRemoveRows(QModelIndex(), row, row);
  entries_.removeAt(row);
  endRemoveRows();
  emit countChanged();
  if (row < current_) {
    --current_;
    emit currentIndexChanged();
  } else if (row == current_) {
    current_ = entries_.isEmpty() ? -1 : qMin(row, count() - 1);
    emit currentIndexChanged();
    emit currentRemoved();
  }
  emit changed();
}

void SnapshotQueue::setCurrentIndex(int index) {
  if (index < -1 || index >= count() || index == current_) return;
  current_ = index;
  emit currentIndexChanged();
  emit changed();
}

int SnapshotQueue::nextIndex() const {
  if (entries_.isEmpty()) return -1;
  if (shuffle_) return randomOther();
  if (current_ + 1 < count()) return current_ + 1;
  return loop_ ? 0 : -1;
}

int SnapshotQueue::previousIndex() const {
  if (entries_.isEmpty()) return -1;
  if (shuffle_) return randomOther();
  if (current_ > 0) return current_ - 1;
  return loop_ ? count() - 1 : -1;
}

int SnapshotQueue::resumeIndex() const {
  if (entries_.isEmpty()) return -1;
  return qMax(current_, 0);
}

void SnapshotQueue::insertNext(const QList<QUrl>& sources) {
  if (sources.isEmpty()) return;
  const int first = current_ + 1;
  beginInsertRows(QModelIndex(), first,
                  first + static_cast<int>(sources.size()) - 1);
  for (qsizetype i = 0; i < sources.size(); ++i) {
    entries_.insert(first + i,
                    owl::library::database::sources::entryFor(sources.at(i)));
  }
  endInsertRows();
  emit countChanged();
  emit changed();
}

void SnapshotQueue::describe(const QUrl& source, const QString& title,
                             qint64 duration_ms, const QUrl& /*image*/) {
  for (int row = 0; row < count(); ++row) {
    owl::library::database::sources::Entry& entry = entries_[row];
    if (entry.source != source) continue;
    if (!title.isEmpty()) entry.title = title;
    if (duration_ms >= 0) entry.duration_ms = duration_ms;
    emit dataChanged(index(row), index(row), {kNameRole, kDurationRole});
    emit changed();
  }
}

void SnapshotQueue::fill(const QList<QUrl>& sources) {
  const QUrl current = source(current_);
  QList<owl::library::database::sources::Entry> entries;
  entries.reserve(sources.size() + 1);
  if (!current.isEmpty() && !sources.contains(current)) {
    entries.append(entries_.at(current_));
  }
  for (const QUrl& item : sources) {
    const int was = indexOf(item);
    entries.append(was >= 0 ? entries_.at(was)
                            : owl::library::database::sources::entryFor(item));
  }
  beginResetModel();
  entries_ = std::move(entries);
  current_ = -1;
  for (int row = 0; row < count() && !current.isEmpty(); ++row) {
    if (entries_.at(row).source == current) {
      current_ = row;
      break;
    }
  }
  endResetModel();
  emit countChanged();
  emit currentIndexChanged();
  emit changed();
}

SavedQueue SnapshotQueue::snapshot() const {
  SavedQueue state;
  state.current = current_;
  state.entries.reserve(static_cast<size_t>(entries_.size()));
  for (const owl::library::database::sources::Entry& entry : entries_) {
    SavedEntry item;
    item.source = entry.source.toString(QUrl::FullyEncoded).toStdString();
    item.duration = entry.duration_ms;
    if (!entry.title.isEmpty()) item.title = entry.title.toStdString();
    if (entry.aspect > 0) item.aspect = entry.aspect;
    state.entries.push_back(std::move(item));
  }
  return state;
}

void SnapshotQueue::restore(const SavedQueue& saved) {
  beginResetModel();
  entries_.clear();
  entries_.reserve(static_cast<qsizetype>(saved.entries.size()));
  for (const SavedEntry& item : saved.entries) {
    entries_.append(owl::library::database::sources::entryFor(
        QUrl(QString::fromStdString(item.source)), item.duration,
        QString::fromStdString(item.title.value_or("")),
        item.aspect.value_or(0)));
  }
  current_ = saved.current >= 0 && saved.current < count() ? saved.current : -1;
  endResetModel();
  emit countChanged();
  emit currentIndexChanged();
}

void SnapshotQueue::factsChanged(const QList<QUrl>& sources) {
  const QSet<QUrl> learnt(sources.cbegin(), sources.cend());
  for (int row = 0; row < count(); ++row) {
    owl::library::database::sources::Entry& entry = entries_[row];
    if (!learnt.contains(entry.source) ||
        !owl::library::database::sources::learnFacts(entry)) {
      continue;
    }
    emit dataChanged(index(row), index(row), {kAspectRole, kDurationRole});
  }
}

int SnapshotQueue::randomOther() const {
  if (count() < 2) return current_ < 0 ? 0 : current_;
  int index = current_;
  while (index == current_) {
    index = static_cast<int>(QRandomGenerator::global()->bounded(count()));
  }
  return index;
}

SnapshotQueue* SnapshotQueue::inOrder(const owl::library::MediaList* list,
                                      int row, const QList<QUrl>& order,
                                      QObject* parent) {
  if (!list || row < 0 || row >= list->count()) return nullptr;
  if (qobject_cast<const PlayQueue*>(list)) return nullptr;  // A playlist.
  // The list's own entries, each once: a stale order, or a search's, isn't.
  const QList<QUrl> own = list->sources();
  if (order.size() != own.size() || QSet<QUrl>(order.cbegin(), order.cend()) !=
                                        QSet<QUrl>(own.cbegin(), own.cend())) {
    return nullptr;
  }
  return new SnapshotQueue(
      order, static_cast<int>(order.indexOf(list->source(row))), parent);
}

}  // namespace owl::library::playlist

#include "moc_snapshotqueue.cpp"  // IWYU pragma: keep
