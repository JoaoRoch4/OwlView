// SPDX-License-Identifier: BSD-3-Clause

#include "playlistmodel.h"

#include <QByteArray>
#include <QDateTime>
#include <QFileInfo>
#include <QHash>
#include <QRandomGenerator>
#include <QSet>
#include <QVariant>
#include <algorithm>
#include <ranges>
#include <utility>

#include "mediakind.h"
#include "naturalorder.h"
#include "thumbservice.h"

PlaylistModel::PlaylistModel(QObject* parent) : QAbstractListModel(parent) {
  if (ThumbService* thumbs = ThumbService::instance()) {
    connect(thumbs, &ThumbService::factsChanged, this,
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
    entries_.append(entryFor(QUrl(QString::fromStdString(item.source)),
                             item.duration,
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
      return ThumbService::imageUrl(entry.source);
    case kDurationRole:
      return entry.duration_ms;
    case kAspectRole:
      return entry.aspect;
    case kExtRole:
      return entry.ext;
    case kKindRole:
      switch (entry.kind) {
        case MediaKind::kVideo:
          return QStringLiteral("video");
        case MediaKind::kAudio:
          return QStringLiteral("audio");
        case MediaKind::kImage:
          return QStringLiteral("image");
        case MediaKind::kNone:
          break;
      }
      // A page link (YouTube…), or a stream with no media extension.
      return QStringLiteral("link");
    default:
      return {};
  }
}

QHash<int, QByteArray> PlaylistModel::roleNames() const {
  return {{kSourceRole, "source"},     {kNameRole, "name"},
          {kIsMovieRole, "isMovie"},   {kThumbnailRole, "thumbnail"},
          {kDurationRole, "duration"}, {kAspectRole, "aspect"},
          {kExtRole, "ext"},           {kKindRole, "kind"}};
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
  emit shuffleChanged();
}

void PlaylistModel::setLoop(bool loop) {
  if (loop == loop_) return;
  loop_ = loop;
  emit loopChanged();
}

int PlaylistModel::append(const QList<QUrl>& sources) {
  if (sources.isEmpty()) return -1;
  const int first = count();
  beginInsertRows(QModelIndex(), first,
                  first + static_cast<int>(sources.size()) - 1);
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

void PlaylistModel::insertAfterCurrent(const QList<QUrl>& sources) {
  if (sources.isEmpty()) return;
  // One block (a folder's files): one insert, one count change, one save.
  const int first = current_ + 1;
  beginInsertRows(QModelIndex(), first,
                  first + static_cast<int>(sources.size()) - 1);
  QList<Entry> block;
  block.reserve(sources.size());
  for (const QUrl& source : sources) block.append(entryFor(source));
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

void PlaylistModel::sort(SortKey key, bool ascending) {
  if (count() < 2) return;
  // Names in natural order ("ep2" before "ep10", naturalCompare), as the
  // folder listing; a link's title stands for its name. Unknown values go
  // last either way.
  const auto name = [](const Entry& entry) {
    return entry.title.isEmpty() ? entry.name : entry.title;
  };
  // What the files say, read once rather than at every comparison.
  struct Facts {
    qint64 size = -1;
    qint64 modified = -1;
    QString folder;
    int kind = 4;  // Video, audio, picture, link, other.
  };
  QHash<QUrl, Facts> facts;
  if (key != ByName && key != ByDuration) {
    for (const Entry& entry : std::as_const(entries_)) {
      Facts& fact = facts[entry.source];
      if (entry.source.isLocalFile()) {
        const QFileInfo file(entry.source.toLocalFile());
        if (file.exists()) {
          fact.size = file.size();
          fact.modified = file.lastModified().toMSecsSinceEpoch();
        }
        fact.folder = file.absolutePath();
      }
      switch (entry.kind) {
        case MediaKind::kVideo:
          fact.kind = 0;
          break;
        case MediaKind::kAudio:
          fact.kind = 1;
          break;
        case MediaKind::kImage:
          fact.kind = 2;
          break;
        case MediaKind::kNone:
          fact.kind =
              entry.source.scheme().startsWith(QLatin1String("http")) ? 3 : 4;
          break;
      }
    }
  }
  // Compares known numbers, the unknown (< 0) last; 0 when equal.
  const auto numbers = [ascending](qint64 a, qint64 b) {
    if ((a < 0) != (b < 0)) return a < 0 ? 1 : -1;
    if (a == b) return 0;
    return (a < b) == ascending ? -1 : 1;
  };
  const auto before = [&](const Entry& a, const Entry& b) {
    int order = 0;
    switch (key) {
      case ByDuration:
        order = numbers(a.duration_ms, b.duration_ms);
        break;
      case ByDate:
        order = numbers(facts.value(a.source).modified,
                        facts.value(b.source).modified);
        break;
      case BySize:
        order = numbers(facts.value(a.source).size, facts.value(b.source).size);
        break;
      case ByType:
        order = numbers(facts.value(a.source).kind, facts.value(b.source).kind);
        break;
      case ByFolder: {
        const QString& x = facts[a.source].folder;
        const QString& y = facts[b.source].folder;
        if (x.isEmpty() != y.isEmpty()) return y.isEmpty();  // Links last.
        order = naturalCompare(x, y);
        if (!ascending) order = -order;
        break;
      }
      case ByName:
        break;
    }
    if (order != 0) return order < 0;
    // Then by name, which is also ByName itself.
    const int by_name = naturalCompare(name(a), name(b));
    return key == ByName && !ascending ? by_name > 0 : by_name < 0;
  };
  const QUrl current = current_ >= 0 ? entries_.at(current_).source : QUrl();
  beginResetModel();
  std::stable_sort(entries_.begin(), entries_.end(), before);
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

bool PlaylistModel::isAt(const QUrl& source, const QString& path) {
  if (!source.isLocalFile() || path.isEmpty()) return false;
  const QString file = source.toLocalFile();
  // "Movies" must not match "Movies2/clip.mp4".
  return file == path || file.startsWith(path + QLatin1Char('/'));
}

int PlaylistModel::relocate(const QUrl& from, const QUrl& to) {
  const QString old_path = from.toLocalFile();
  const QString new_path = to.toLocalFile();
  int moved = 0;
  for (int row = 0; row < count(); ++row) {
    Entry& entry = entries_[row];
    if (!isAt(entry.source, old_path)) continue;
    const QUrl source = QUrl::fromLocalFile(
        new_path + entry.source.toLocalFile().mid(old_path.size()));
    if (entry.source == last_) last_ = source;
    if (entry.source == top_) top_ = source;
    entry = entryFor(source, entry.duration_ms, entry.title, entry.aspect);
    emit dataChanged(index(row), index(row));
    ++moved;
  }
  if (moved > 0) save();
  return moved;
}

void PlaylistModel::removeAt(const QUrl& url) {
  const QString path = url.toLocalFile();
  for (int row = count() - 1; row >= 0; --row) {
    if (isAt(entries_.at(row).source, path)) remove(row);
  }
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
                                             const QString& title,
                                             double aspect) {
  const QString name = nameOf(source);
  const MediaKind kind = mediaKindOf(name);
  Entry entry{.source = source,
              .name = name,
              .kind = kind,
              // A link wears the design's "mp4" badge (README §15): what
              // yt-dlp hands the player is an MP4 file.
              .ext = kind == MediaKind::kNone
                         ? QStringLiteral("mp4")
                         : QFileInfo(name).suffix().toLower(),
              .movie = kind != MediaKind::kAudio,
              .duration_ms = duration_ms,
              .title = title,
              .aspect = aspect};
  // What the page table knows already; the rest is learnt in the
  // background (factsChanged).
  if (ThumbService* thumbs = ThumbService::instance()) {
    const ThumbService::Facts facts = thumbs->facts(source);
    if (entry.aspect <= 0) entry.aspect = facts.aspect;
    if (entry.duration_ms < 0) entry.duration_ms = facts.duration_ms;
    if (entry.aspect <= 0 || entry.duration_ms < 0) thumbs->want({source});
  }
  return entry;
}

void PlaylistModel::describe(const QUrl& source, const QString& title,
                             qint64 duration_ms, const QUrl& image) {
  // Its picture, fetched by ThumbService when the frame shows: first, so the
  // frame's image://thumb/ address exists by the dataChanged below.
  if (ThumbService* thumbs = ThumbService::instance()) {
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
  ThumbService* thumbs = ThumbService::instance();
  if (!thumbs) return;
  const QSet<QUrl> changed(sources.cbegin(), sources.cend());
  bool any = false;
  for (int row = 0; row < count(); ++row) {
    Entry& entry = entries_[row];
    if (!changed.contains(entry.source)) continue;
    const ThumbService::Facts facts = thumbs->facts(entry.source);
    const double aspect = facts.aspect > 0 ? facts.aspect : entry.aspect;
    const qint64 duration = facts.duration_ms >= 0 && entry.duration_ms < 0
                                ? facts.duration_ms
                                : entry.duration_ms;
    if (aspect == entry.aspect && duration == entry.duration_ms) continue;
    entry.aspect = aspect;
    entry.duration_ms = duration;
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

#include "moc_playlistmodel.cpp"  // IWYU pragma: keep
