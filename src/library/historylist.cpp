// SPDX-License-Identifier: BSD-3-Clause

#include "historylist.h"

#include <QDateTime>
#include <QSet>
#include <optional>
#include <rfl/json.hpp>
#include <string>
#include <utility>

#include "mediakind.h"
#include "thumbservice.h"

namespace owl::library {

namespace {

SavedSeen savedOf(const owl::library::database::sources::Entry& entry,
                  qint64 seen_at) {
  SavedSeen item;
  item.source = entry.source.toString(QUrl::FullyEncoded).toStdString();
  item.seen_at = seen_at;
  if (!entry.title.isEmpty()) item.title = entry.title.toStdString();
  item.duration = entry.duration_ms;
  if (entry.aspect > 0) item.aspect = entry.aspect;
  return item;
}

owl::library::database::sources::Entry entryOf(const SavedSeen& item) {
  return owl::library::database::sources::entryFor(
      QUrl(QString::fromStdString(item.source)), item.duration,
      QString::fromStdString(item.title.value_or("")), item.aspect.value_or(0));
}

}  // namespace

HistoryList::HistoryList(QObject* parent)
    : MediaList(parent),
      now_([] { return QDateTime::currentSecsSinceEpoch(); }),
      state_(QStringLiteral("history.json")) {
  had_file_ = state_.exists();
  if (had_file_) {
    auto read = rfl::json::read<SavedSeenList, rfl::DefaultIfMissing>(
        state_.load().toStdString());
    if (read) {
      for (const SavedSeen& item : read->entries) {
        if (entries_.size() >= kLimit) break;
        entries_.append(entryOf(item));
        seen_at_.append(item.seen_at);
      }
    } else {
      state_.setAside();
    }
  }
  // A copy on the GUI thread; the JSON is made on the writing thread.
  state_.setSnapshot([this] {
    SavedSeenList state;
    state.entries.reserve(static_cast<size_t>(entries_.size()));
    for (qsizetype row = 0; row < entries_.size(); ++row) {
      state.entries.push_back(savedOf(entries_.at(row), seen_at_.at(row)));
    }
    return owl::core::StateFile::Serializer([state = std::move(state)] {
      return QByteArray::fromStdString(rfl::json::write(state));
    });
  });
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    connect(thumbs, &owl::media::thumbs::ThumbService::factsChanged, this,
            &HistoryList::factsChanged);
  }
}

int HistoryList::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : count();
}

QVariant HistoryList::data(const QModelIndex& index, int role) const {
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

QString HistoryList::title() const { return tr("History"); }

QUrl HistoryList::source(int row) const {
  return row >= 0 && row < count() ? entries_.at(row).source : QUrl();
}

QString HistoryList::name(int row) const {
  return data(index(row), kNameRole).toString();
}

int HistoryList::indexOf(const QUrl& source) const {
  const QString key = owl::library::database::sources::keyOf(source);
  for (int row = 0; row < count(); ++row) {
    if (owl::library::database::sources::keyOf(entries_.at(row).source) ==
        key) {
      return row;
    }
  }
  return -1;
}

QList<QUrl> HistoryList::sources() const {
  QList<QUrl> sources;
  sources.reserve(entries_.size());
  for (const owl::library::database::sources::Entry& entry : entries_) {
    sources.append(entry.source);
  }
  return sources;
}

int HistoryList::relocate(const QUrl& from, const QUrl& to) {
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
  if (moved > 0) changed();
  return moved;
}

void HistoryList::removeAt(const QUrl& url) {
  const QString path = url.toLocalFile();
  for (int row = count() - 1; row >= 0; --row) {
    if (owl::library::database::sources::isAt(entries_.at(row).source, path)) {
      remove(row);
    }
  }
}

void HistoryList::remove(int row) {
  if (row < 0 || row >= count()) return;
  beginRemoveRows(QModelIndex(), row, row);
  entries_.removeAt(row);
  seen_at_.removeAt(row);
  endRemoveRows();
  emit countChanged();
  changed();
}

void HistoryList::clear() {
  if (entries_.isEmpty()) return;
  beginRemoveRows(QModelIndex(), 0, count() - 1);
  entries_.clear();
  seen_at_.clear();
  endRemoveRows();
  emit countChanged();
  changed();
}

void HistoryList::record(const QUrl& source, const QString& title) {
  if (source.isEmpty()) return;
  if (const int was = indexOf(source); was >= 0) {
    if (was > 0) {
      // Moved, not removed and inserted: a removal would make MediaLists
      // forget its saved position.
      beginMoveRows(QModelIndex(), was, was, QModelIndex(), 0);
      entries_.move(was, 0);
      seen_at_.move(was, 0);
      endMoveRows();
    }
    seen_at_[0] = now_();
    if (!title.isEmpty() && title != entries_.at(0).title) {
      entries_[0].title = title;
      emit dataChanged(index(0), index(0), {kNameRole});
    }
    changed();
    return;
  }
  beginInsertRows(QModelIndex(), 0, 0);
  entries_.prepend(
      owl::library::database::sources::entryFor(source, -1, title));
  seen_at_.prepend(now_());
  endInsertRows();
  if (count() > kLimit) {
    beginRemoveRows(QModelIndex(), kLimit, count() - 1);
    entries_.resize(kLimit);
    seen_at_.resize(kLimit);
    endRemoveRows();
  }
  emit countChanged();
  changed();
}

void HistoryList::describe(const QUrl& source, const QString& title,
                           qint64 duration_ms, const QUrl& /*image*/) {
  const int row = indexOf(source);
  if (row < 0) return;
  owl::library::database::sources::Entry& entry = entries_[row];
  if (!title.isEmpty()) entry.title = title;
  if (duration_ms >= 0) entry.duration_ms = duration_ms;
  emit dataChanged(index(row), index(row), {kNameRole, kDurationRole});
  changed();
}

void HistoryList::seed(const QList<SavedSeen>& entries) {
  if (!entries_.isEmpty() || entries.isEmpty()) return;
  const qsizetype size = qMin<qsizetype>(entries.size(), kLimit);
  beginInsertRows(QModelIndex(), 0, static_cast<int>(size) - 1);
  for (qsizetype row = 0; row < size; ++row) {
    entries_.append(entryOf(entries.at(row)));
    seen_at_.append(entries.at(row).seen_at);
  }
  endInsertRows();
  emit countChanged();
  changed();
}

void HistoryList::flush() { state_.flushAndWait(); }

void HistoryList::factsChanged(const QList<QUrl>& sources) {
  const QSet<QUrl> learnt(sources.cbegin(), sources.cend());
  bool any = false;
  for (int row = 0; row < count(); ++row) {
    owl::library::database::sources::Entry& entry = entries_[row];
    if (!learnt.contains(entry.source) ||
        !owl::library::database::sources::learnFacts(entry)) {
      continue;
    }
    emit dataChanged(index(row), index(row), {kAspectRole, kDurationRole});
    any = true;
  }
  if (any) changed();
}

void HistoryList::changed() { state_.markDirty(); }

}  // namespace owl::library

#include "moc_historylist.cpp"  // IWYU pragma: keep
