// SPDX-License-Identifier: BSD-3-Clause

#include "snapshotqueue.h"

// Stubs until the test has failed.
SnapshotQueue::SnapshotQueue(const QList<QUrl>& /*sources*/, int /*current*/,
                             QObject* parent)
    : PlayQueue(parent) {}
int SnapshotQueue::rowCount(const QModelIndex& /*parent*/) const { return 0; }
QVariant SnapshotQueue::data(const QModelIndex& /*index*/, int /*role*/) const {
  return {};
}
QString SnapshotQueue::title() const { return {}; }
QUrl SnapshotQueue::source(int /*row*/) const { return {}; }
QString SnapshotQueue::name(int /*row*/) const { return {}; }
int SnapshotQueue::indexOf(const QUrl& /*source*/) const { return -1; }
QList<QUrl> SnapshotQueue::sources() const { return {}; }
int SnapshotQueue::relocate(const QUrl& /*from*/, const QUrl& /*to*/) {
  return 0;
}
void SnapshotQueue::removeAt(const QUrl& /*url*/) {}
void SnapshotQueue::remove(int /*row*/) {}
void SnapshotQueue::setCurrentIndex(int /*index*/) {}
int SnapshotQueue::nextIndex() const { return -1; }
int SnapshotQueue::previousIndex() const { return -1; }
int SnapshotQueue::resumeIndex() const { return -1; }
void SnapshotQueue::insertNext(const QList<QUrl>& /*sources*/) {}
void SnapshotQueue::describe(const QUrl& /*source*/, const QString& /*title*/,
                             qint64 /*duration_ms*/, const QUrl& /*image*/) {}
void SnapshotQueue::fill(const QList<QUrl>& /*sources*/) {}
SavedQueue SnapshotQueue::snapshot() const { return {}; }
void SnapshotQueue::restore(const SavedQueue& /*saved*/) {}
void SnapshotQueue::factsChanged(const QList<QUrl>& /*sources*/) {}
int SnapshotQueue::randomOther() const { return -1; }

#include "moc_snapshotqueue.cpp"  // IWYU pragma: keep
