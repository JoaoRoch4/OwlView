// SPDX-License-Identifier: BSD-3-Clause

#include "medialists.h"

#include <QByteArray>
#include <QSettings>
#include <rfl/json.hpp>
#include <utility>

#include "mediadb.h"
#include "mediaentry.h"
#include "playlistdata.h"
#include "playlistlibrary.h"
#include "playlistmodel.h"
#include "positionbook.h"
#include "seedlists.h"
#include "snapshotqueue.h"

namespace owl::library {

namespace {

const QString kHistory = QStringLiteral("history");
const QString kOnline = QStringLiteral("online");
const QString kDevice = QStringLiteral("device");
/** Set once the played videos left the playlists (the update of 2026-11-16). */
const QString kPlayedLeftKey = QStringLiteral("lists/playedLeftPlaylists");
const QString kTabKey = QStringLiteral("drawer/tab");

}  // namespace

MediaLists::MediaLists(QObject* parent)
    : owl::presentation::ui::Tabs(parent),
      history_(new HistoryList(this)),
      online_(new OnlineList(this)),
      device_(new owl::library::database::DeviceList(this)),
      queue_state_(std::make_unique<owl::core::StateFile>(
          QStringLiteral("queue.json"))) {
  watch(history_);
  watch(online_);
  connect(this, &MediaLists::shownChanged, this, &MediaLists::addTargetChanged);
  // The queue as it was when it last changed: the player's queue may be gone
  // by the last write (the app closing).
  queue_state_->setSnapshot([this] {
    return owl::core::StateFile::Serializer([state = pending_queue_] {
      return QByteArray::fromStdString(rfl::json::write(state));
    });
  });
  adopt(QSettings().value(kTabKey).toString());
  refresh();
}

MediaLists::~MediaLists() = default;

void MediaLists::componentComplete() {
  complete_ = true;
  // The update of 2026-11-15: the tabs of before were the history.
  if (library_ && !history_->hadFile() && !online_->hadFile()) {
    const Seeds seeds =
        seedsFrom(library_->savedState(), [this](const QString& key) -> qint64 {
          return positions_ ? positions_->notedAt(key) : 0;
        });
    history_->seed(seeds.history);
    online_->seed(seeds.online);
    history_->flush();
    online_->flush();
  }
  // The update of 2026-11-16 (the user's request): until 2026-11-15 all that
  // played went into the playlist on show, so the playlists held the history
  // twice over. What the history holds leaves them, once; the history keeps
  // it, and what is added by hand later stays.
  QSettings settings;
  if (library_ && !settings.value(kPlayedLeftKey, false).toBool()) {
    settings.setValue(kPlayedLeftKey, true);
    for (owl::library::playlist::PlaylistModel* playlist : library_->all()) {
      for (int row = playlist->count() - 1; row >= 0; --row) {
        if (history_->indexOf(playlist->source(row)) >= 0) {
          playlist->remove(row);
        }
      }
    }
  }
  if (current().isEmpty()) {
    adopt(library_ && library_->count() > 0
              ? QString::number(library_->shownIndex())
              : kHistory);
    announceShown();
  }
  restoreQueue();
}

void MediaLists::setLibrary(owl::library::playlist::PlaylistLibrary* library) {
  if (library == library_) return;
  if (library_) library_->disconnect(this);
  library_ = library;
  if (library_) {
    connect(library_, &owl::library::playlist::PlaylistLibrary::entriesRemoved,
            this, &MediaLists::forgetRemoved);
    // A playlist closed moves the one on show: the tab follows it.
    connect(library_,
            &owl::library::playlist::PlaylistLibrary::shownIndexChanged, this,
            [this] {
              bool number = false;
              static_cast<void>(current().toInt(&number));
              if (!number) return;
              adopt(QString::number(library_->shownIndex()));
              QSettings().setValue(kTabKey, current());
              announceShown();
            });
    // A playlist made or closed: the first one may be another.
    for (const auto rows : {&QAbstractItemModel::rowsInserted,
                            &QAbstractItemModel::rowsRemoved}) {
      connect(library_, rows, this, [this] {
        refresh();
        emit addTargetChanged();
        announceShown();
      });
    }
    // A playlist renamed or filled: its tab's title and count.
    connect(library_, &QAbstractItemModel::dataChanged, this,
            &MediaLists::refresh);
    connect(library_, &QAbstractItemModel::modelReset, this,
            &MediaLists::refresh);
  }
  refresh();
  emit libraryChanged();
  announceShown();
}

void MediaLists::setPositions(owl::library::home::PositionBook* positions) {
  if (positions == positions_) return;
  positions_ = positions;
  emit positionsChanged();
}

void MediaLists::setQueue(owl::library::playlist::PlayQueue* queue) {
  if (queue == queue_) return;
  for (const QMetaObject::Connection& connection :
       std::as_const(queue_connections_)) {
    disconnect(connection);
  }
  queue_connections_.clear();
  queue_ = queue;
  if (auto* frozen =
          qobject_cast<owl::library::playlist::SnapshotQueue*>(queue_.data())) {
    queue_connections_ = {
        connect(frozen, &owl::library::playlist::SnapshotQueue::changed, this,
                &MediaLists::noteQueue),
        connect(frozen, &QAbstractItemModel::rowsRemoved, this,
                &MediaLists::forgetRemoved),
    };
  } else if (queue_) {
    queue_connections_ = {
        connect(queue_, &owl::library::playlist::PlayQueue::currentIndexChanged,
                this, &MediaLists::noteQueue),
    };
  }
  if (library_) {
    library_->setPlaying(static_cast<int>(library_->all().indexOf(
        qobject_cast<owl::library::playlist::PlaylistModel*>(queue_.data()))));
  }
  noteQueue();
  emit queueChanged();
}

MediaList* MediaLists::shownList() const {
  if (current() == kOnline) return online_;
  if (current() == kDevice) return device_;
  bool number = false;
  const int row = current().toInt(&number);
  if (number && library_ && library_->at(row)) return library_->at(row);
  return history_;
}

owl::library::playlist::PlaylistModel* MediaLists::addTarget() const {
  if (auto* shown =
          qobject_cast<owl::library::playlist::PlaylistModel*>(shownList())) {
    return shown;
  }
  return library_ ? library_->at(0) : nullptr;
}

void MediaLists::announceShown() {
  // Once per change: showTab() moves the library's shown playlist too, which
  // comes back here.
  MediaList* list = shownList();
  if (current() == announced_tab_ && list == announced_list_) return;
  announced_tab_ = current();
  announced_list_ = list;
  emit shownChanged();
}

void MediaLists::showTab(const QString& tab) {
  // Not skipped when tab is the one kept: a playlist's row may name another
  // playlist by now (one closed, one made), and the library shows it too.
  adopt(tab);
  QSettings().setValue(kTabKey, tab);
  bool number = false;
  const int row = tab.toInt(&number);
  if (number && library_) library_->show(row);
  announceShown();
}

void MediaLists::setCurrent(const QString& key) {
  if (indexOf(key) < 0) return;
  showTab(key);
}

QList<owl::presentation::ui::TabEntry> MediaLists::entriesNow() const {
  QList<owl::presentation::ui::TabEntry> entries{
      {.key = kHistory,
       .title = tr("History"),
       .icon = QStringLiteral("history")},
      {.key = kOnline, .title = tr("Online"), .icon = QStringLiteral("globe")},
      {.key = kDevice,
       .title = tr("Device"),
       .icon = QStringLiteral("smartphone")},
  };
  if (library_ == nullptr) return entries;
  for (int row = 0; row < library_->count(); ++row) {
    const QModelIndex index = library_->index(row);
    entries.append(
        {.key = QString::number(row),
         .title = index.data(owl::library::playlist::PlaylistLibrary::kNameRole)
                      .toString(),
         .count =
             index.data(owl::library::playlist::PlaylistLibrary::kCountRole)
                 .toInt()});
  }
  return entries;
}

void MediaLists::record(const QUrl& source, const QString& title) {
  history_->record(source, title);
  online_->record(source, title);
}

void MediaLists::recordLink(const QUrl& source) {
  online_->record(source, QString());
}

void MediaLists::nameLink(const QUrl& source, const QString& title) {
  online_->describe(source, title, -1, QUrl());
}

void MediaLists::describe(const QUrl& source, const QString& title,
                          qint64 duration_ms, const QUrl& image) {
  history_->describe(source, title, duration_ms, image);
  online_->describe(source, title, duration_ms, image);
}

void MediaLists::relocateAll(const QUrl& from, const QUrl& to) {
  // The database's media and files' facts too, so a post's tags follow the
  // file (the 1080p copy in the original's place, a rename): off this
  // thread, in order.
  if (from.isLocalFile() && to.isLocalFile()) {
    if (owl::library::database::MediaDb* db =
            owl::library::database::MediaDb::instance()) {
      db->moveLater(from.toLocalFile(), to.toLocalFile());
    }
  }
  history_->relocate(from, to);
  online_->relocate(from, to);
  device_->relocate(from, to);
  if (library_) library_->relocateAll(from, to);
  if (auto* frozen =
          qobject_cast<owl::library::playlist::SnapshotQueue*>(queue_.data())) {
    frozen->relocate(from, to);
  }
}

void MediaLists::removeAll(const QUrl& url) {
  history_->removeAt(url);
  online_->removeAt(url);
  device_->removeAt(url);
  if (library_) library_->removeAll(url);
  if (auto* frozen =
          qobject_cast<owl::library::playlist::SnapshotQueue*>(queue_.data())) {
    frozen->removeAt(url);
  }
}

QList<MediaList*> MediaLists::all() const {
  // The device's too: a video on the phone keeps its saved position.
  QList<MediaList*> lists{history_, online_, device_};
  if (library_) {
    for (owl::library::playlist::PlaylistModel* playlist : library_->all()) {
      lists.append(playlist);
    }
  }
  return lists;
}

QSet<QUrl> MediaLists::allSources() const {
  QSet<QUrl> sources;
  for (const MediaList* list : all()) {
    for (const QUrl& source : list->sources()) sources.insert(source);
  }
  if (queue_) {
    for (const QUrl& source : queue_->sources()) sources.insert(source);
  }
  return sources;
}

QString MediaLists::nameFor(const QUrl& source) const {
  for (const MediaList* list : all()) {
    const int row = list->indexOf(source);
    if (row >= 0) return list->name(row);
  }
  return owl::library::database::sources::nameOf(source);
}

void MediaLists::flushForTesting() { queue_state_->flushAndWait(); }

void MediaLists::forgetRemoved() {
  if (positions_) positions_->forgetAllBut(allSources());
}

void MediaLists::watch(QAbstractItemModel* model) {
  connect(model, &QAbstractItemModel::rowsRemoved, this,
          &MediaLists::forgetRemoved);
}

void MediaLists::noteQueue() {
  owl::library::playlist::SavedQueue state;
  if (const auto* frozen =
          qobject_cast<const owl::library::playlist::SnapshotQueue*>(
              queue_.data())) {
    state = frozen->snapshot();
  } else if (auto* playlist =
                 qobject_cast<owl::library::playlist::PlaylistModel*>(
                     queue_.data());
             playlist && library_) {
    state.playlist =
        QString::number(library_->all().indexOf(playlist)).toStdString();
    state.current = playlist->currentIndex();
  }
  pending_queue_ = std::move(state);
  queue_state_->markDirty();
}

void MediaLists::restoreQueue() {
  owl::library::playlist::PlayQueue* queue = nullptr;
  if (queue_state_->exists()) {
    auto read = rfl::json::read<owl::library::playlist::SavedQueue,
                                rfl::DefaultIfMissing>(
        queue_state_->load().toStdString());
    if (!read) {
      queue_state_->setAside();
    } else if (!read->playlist.empty()) {
      bool number = false;
      const int row = QString::fromStdString(read->playlist).toInt(&number);
      if (number && library_) queue = library_->at(row);
    } else if (!read->entries.empty()) {
      auto* frozen = new owl::library::playlist::SnapshotQueue({}, -1, this);
      frozen->restore(*read);
      queue = frozen;
    }
  } else if (library_) {
    // The update: the playlist that played before goes on.
    queue = library_->at(library_->savedState().playing);
  }
  if (queue == saved_queue_) return;
  saved_queue_ = queue;
  emit savedQueueChanged();
}

}  // namespace owl::library

#include "moc_medialists.cpp"  // IWYU pragma: keep
