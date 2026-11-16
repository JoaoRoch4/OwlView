// SPDX-License-Identifier: BSD-3-Clause

#include "medialists.h"

#include "playlistlibrary.h"
#include "positionbook.h"
#include "snapshotqueue.h"

// Stubs until the test has failed.
MediaLists::MediaLists(QObject* parent)
    : QObject(parent),
      history_(new HistoryList(this)),
      online_(new OnlineList(this)) {}
MediaLists::~MediaLists() = default;
void MediaLists::componentComplete() {}
void MediaLists::setLibrary(PlaylistLibrary* library) { library_ = library; }
void MediaLists::setPositions(PositionBook* positions) {
  positions_ = positions;
}
void MediaLists::setQueue(PlayQueue* queue) { queue_ = queue; }
MediaList* MediaLists::shownList() const { return nullptr; }
void MediaLists::showTab(const QString& /*tab*/) {}
void MediaLists::record(const QUrl& /*source*/, const QString& /*title*/) {}
void MediaLists::describe(const QUrl& /*source*/, const QString& /*title*/,
                          qint64 /*duration_ms*/, const QUrl& /*image*/) {}
void MediaLists::relocateAll(const QUrl& /*from*/, const QUrl& /*to*/) {}
void MediaLists::removeAll(const QUrl& /*url*/) {}
QList<MediaList*> MediaLists::all() const { return {}; }
QSet<QUrl> MediaLists::allSources() const { return {}; }
QString MediaLists::nameFor(const QUrl& /*source*/) const { return {}; }
void MediaLists::flushForTesting() {}
void MediaLists::forgetRemoved() {}
void MediaLists::watch(QAbstractItemModel* /*model*/) {}
void MediaLists::restoreQueue() {}

#include "moc_medialists.cpp"  // IWYU pragma: keep
