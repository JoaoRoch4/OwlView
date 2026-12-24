// SPDX-License-Identifier: BSD-3-Clause

#include "playlistmodel.h"

#include <QByteArray>
#include <QHash>
#include <QRandomGenerator>
#include <QSet>
#include <QVariant>
#include <algorithm>
#include <ranges>
#include <utility>

#include "entryorder.h"
#include "mediadb.h"
#include "mediakind.h"
#include "thumbservice.h"

namespace owl::library::playlist {

PlaylistModel::PlaylistModel(QObject* parent) : PlayQueue(parent) {
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    connect(thumbs, &owl::media::thumbs::ThumbService::factsChanged, this,
            &PlaylistModel::factsChanged);
  }
}

SavedPlaylist PlaylistModel::snapshot() const {
  SavedPlaylist state;
  state.name = title_.toStdString();
  state.current = current_;
  if (!last_.isEmpty()) {
    state.last = last_.toString(QUrl::FullyEncoded).toStdString();
  }
  if (!top_.isEmpty()) {
    state.top = top_.toString(QUrl::FullyEncoded).toStdString();
  }
  state.entries.reserve(static_cast<size_t>(entries_.size()));
  for (const Entry& entry : entries_) {
    SavedEntry item;
    item.source = entry.source.toString(QUrl::FullyEncoded).toStdString();
    item.duration = entry.duration_ms;
    if (!entry.title.isEmpty()) item.title = entry.title.toStdString();
    if (entry.aspect > 0) item.aspect = entry.aspect;
    state.entries.push_back(std::move(item));
  }
  return state;
}

void PlaylistModel::restore(const SavedPlaylist& saved) {
  beginResetModel();
  entries_.clear();
  entries_.reserve(static_cast<qsizetype>(saved.entries.size()));
  for (const SavedEntry& item : saved.entries) {
    entries_.append(owl::library::database::sources::entryFor(
        QUrl(QString::fromStdString(item.source)), item.duration,
        QString::fromStdString(item.title.value_or("")),
        item.aspect.value_or(0)));
  }
  // -1 stays -1: the player was closed (it read as the first entry before
  // 2026-10-25, which then loaded paused at start).
  current_ = entries_.isEmpty() || saved.current < 0
                 ? -1
                 : qMin(saved.current, count() - 1);
  last_ = saved.last      ? QUrl(QString::fromStdString(*saved.last))
          : current_ >= 0 ? entries_.at(current_).source
                          : QUrl();
  top_ = saved.top ? QUrl(QString::fromStdString(*saved.top)) : QUrl();
  title_ = QString::fromStdString(saved.name);
  known_duration_ms_ = 0;
  for (const Entry& entry : std::as_const(entries_)) {
    known_duration_ms_ += qMax<qint64>(entry.duration_ms, 0);
  }
  endResetModel();
  emit countChanged();
  emit currentIndexChanged();
  emit titleChanged();
}

void PlaylistModel::setTitle(const QString& title) {
  if (title == title_) return;
  title_ = title;
  emit titleChanged();
  save();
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
      // image://thumb/…: made, kept and loaded by ThumbService at the size
      // the frame shows.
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

bool PlaylistModel::reorderable() const { return true; }

bool PlaylistModel::clearable() const { return true; }

bool PlaylistModel::addable() const { return true; }

QList<QUrl> PlaylistModel::sources() const {
  QList<QUrl> sources;
  sources.reserve(entries_.size());
  for (const Entry& entry : entries_) sources.append(entry.source);
  return sources;
}

void PlaylistModel::setCurrentIndex(int index) {
  if (index < -1 || index >= count() || index == current_) return;
  current_ = index;
  if (current_ >= 0) last_ = entries_.at(current_).source;
  emit currentIndexChanged();
  save();
}

void PlaylistModel::setViewTop(int index) {
  const QUrl top =
      index >= 0 && index < count() ? entries_.at(index).source : QUrl();
  if (top == top_) return;
  top_ = top;
  emit viewTopChanged();  // PlaylistLibrary saves it.
}

int PlaylistModel::resumeIndex() const {
  if (entries_.isEmpty()) return -1;
  if (current_ >= 0) return current_;
  return qMax(indexOf(last_), 0);
}

void PlaylistModel::setShuffle(bool shuffle) {
  if (shuffle == shuffle_) return;
  shuffle_ = shuffle;
}

void PlaylistModel::setLoop(bool loop) {
  if (loop == loop_) return;
  loop_ = loop;
}

int PlaylistModel::append(const QList<QUrl>& sources) {
  if (sources.isEmpty()) return -1;
  const int first = count();
  beginInsertRows(QModelIndex(), first,
                  first + static_cast<int>(sources.size()) - 1);
  for (const QUrl& source : sources) {
    entries_.append(owl::library::database::sources::entryFor(source));
  }
  endInsertRows();
  emit countChanged();
  save();
  return first;
}

int PlaylistModel::appendNew(const QList<QUrl>& sources) {
  QSet<QUrl> had;
  for (const auto& entry : std::as_const(entries_)) had.insert(entry.source);
  QList<QUrl> fresh;
  for (const QUrl& source : sources) {
    if (had.contains(source)) continue;
    had.insert(source);
    fresh.append(source);
  }
  append(fresh);
  return static_cast<int>(fresh.size());
}

int PlaylistModel::insertAfterCurrent(const QUrl& source) {
  const int index = current_ + 1;
  beginInsertRows(QModelIndex(), index, index);
  entries_.insert(index, owl::library::database::sources::entryFor(source));
  endInsertRows();
  emit countChanged();
  save();
  return index;
}

void PlaylistModel::insertNext(const QList<QUrl>& sources) {
  if (sources.isEmpty()) return;
  // One block (a folder's files): one insert, one count change, one save.
  const int first = current_ + 1;
  beginInsertRows(QModelIndex(), first,
                  first + static_cast<int>(sources.size()) - 1);
  QList<Entry> block;
  block.reserve(sources.size());
  for (const QUrl& source : sources) {
    block.append(owl::library::database::sources::entryFor(source));
  }
  entries_.insert(first, sources.size(), Entry());
  std::ranges::move(block, entries_.begin() + first);
  endInsertRows();
  emit countChanged();
  save();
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

void PlaylistModel::sort(owl::library::MediaList::SortKey key, bool ascending) {
  if (count() < 2) return;
  // Read once rather than at every comparison; a link's title stands for
  // its name. The files' facts (date, size, folder) come from what the
  // walks kept (MediaDb), so the tap stats only the files no walk found,
  // not every entry on the shared storage (FUSE) on this thread (S6,
  // docs/otimizacoes-2026-10-25.md).
  QHash<QUrl, owl::library::OrderFacts> facts;
  for (const Entry& entry : std::as_const(entries_)) {
    owl::library::OrderFacts fact = owl::library::orderFacts(
        entry.source, entry.title.isEmpty() ? entry.name : entry.title,
        entry.duration_ms, entry.kind, owl::library::MediaList::ByName);
    if (owl::library::needsFile(key)) {
      const owl::library::FileFacts file =
          owl::library::database::MediaDb::factsOf(entry.source);
      fact.size = file.size;
      fact.modified = file.modified;
      fact.folder = file.folder;
    }
    facts.insert(entry.source, fact);
  }
  const QUrl current = current_ >= 0 ? entries_.at(current_).source : QUrl();
  beginResetModel();
  std::stable_sort(
      entries_.begin(), entries_.end(), [&](const Entry& a, const Entry& b) {
        return owl::library::comesBefore(facts.value(a.source),
                                         facts.value(b.source), key, ascending);
      });
  endResetModel();
  reordered(current);
}

void PlaylistModel::shuffleOrder() {
  if (count() < 2) return;
  const QUrl current = current_ >= 0 ? entries_.at(current_).source : QUrl();
  beginResetModel();
  std::shuffle(entries_.begin(), entries_.end(), *QRandomGenerator::global());
  endResetModel();
  reordered(current);
}

void PlaylistModel::reverse() {
  if (count() < 2) return;
  const QUrl current = current_ >= 0 ? entries_.at(current_).source : QUrl();
  beginResetModel();
  std::reverse(entries_.begin(), entries_.end());
  endResetModel();
  reordered(current);
}

void PlaylistModel::reordered(const QUrl& current) {
  if (current_ >= 0) {
    const auto it = std::find_if(
        entries_.cbegin(), entries_.cend(),
        [&](const Entry& entry) { return entry.source == current; });
    current_ = static_cast<int>(it - entries_.cbegin());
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

QString PlaylistModel::name(int index) const {
  return data(this->index(index), kNameRole).toString();
}

int PlaylistModel::indexOf(const QUrl& source) const {
  for (int row = 0; row < count(); ++row) {
    if (entries_.at(row).source == source) return row;
  }
  return -1;
}

int PlaylistModel::relocate(const QUrl& from, const QUrl& to) {
  const QString old_path = from.toLocalFile();
  const QString new_path = to.toLocalFile();
  int moved = 0;
  for (int row = 0; row < count(); ++row) {
    Entry& entry = entries_[row];
    if (!owl::library::database::sources::isAt(entry.source, old_path)) {
      continue;
    }
    const QUrl source = QUrl::fromLocalFile(
        new_path + entry.source.toLocalFile().mid(old_path.size()));
    if (entry.source == last_) last_ = source;
    if (entry.source == top_) top_ = source;
    entry = owl::library::database::sources::entryFor(
        source, entry.duration_ms, entry.title, entry.aspect);
    emit dataChanged(index(row), index(row));
    ++moved;
  }
  if (moved > 0) save();
  return moved;
}

void PlaylistModel::removeAt(const QUrl& url) {
  const QString path = url.toLocalFile();
  for (int row = count() - 1; row >= 0; --row) {
    if (owl::library::database::sources::isAt(entries_.at(row).source, path)) {
      remove(row);
    }
  }
}

void PlaylistModel::describe(const QUrl& source, const QString& title,
                             qint64 duration_ms, const QUrl& image) {
  // Its picture, fetched by ThumbService when the frame shows: first, so the
  // frame's image://thumb/ address exists by the dataChanged below.
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    thumbs->setRemoteImage(source, image);
  }
  for (int row = 0; row < count(); ++row) {
    Entry& entry = entries_[row];
    if (entry.source != source) continue;
    if (!title.isEmpty()) entry.title = title;
    if (duration_ms >= 0) entry.duration_ms = duration_ms;
    emit dataChanged(index(row), index(row),
                     {kNameRole, kDurationRole, kThumbnailRole});
  }
  save();
}

void PlaylistModel::factsChanged(const QList<QUrl>& sources) {
  const QSet<QUrl> changed(sources.cbegin(), sources.cend());
  bool any = false;
  for (int row = 0; row < count(); ++row) {
    Entry& entry = entries_[row];
    if (!changed.contains(entry.source) ||
        !owl::library::database::sources::learnFacts(entry)) {
      continue;
    }
    emit dataChanged(index(row), index(row), {kAspectRole, kDurationRole});
    any = true;
  }
  if (any) save();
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
  qint64 total = 0;
  for (const Entry& entry : std::as_const(entries_)) {
    total += qMax<qint64>(entry.duration_ms, 0);
  }
  known_duration_ms_ = total;
  emit changed();
}

bool PlaylistModel::holds(const QUrl& path) const {
  // A folder holds what lies in it ("Movies" not "Movies2/…": sources::isAt).
  const QString folder = path.isLocalFile() ? path.toLocalFile() : QString();
  return std::ranges::any_of(entries_, [&](const Entry& entry) {
    return entry.source == path ||
           owl::library::database::sources::isAt(entry.source, folder);
  });
}

}  // namespace owl::library::playlist

#include "moc_playlistmodel.cpp"  // IWYU pragma: keep
