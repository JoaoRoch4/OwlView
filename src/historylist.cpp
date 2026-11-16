// SPDX-License-Identifier: BSD-3-Clause

#include "historylist.h"

// Stubs until the test has failed.
HistoryList::HistoryList(QObject* parent)
    : MediaList(parent), state_(QStringLiteral("history.json")) {}
int HistoryList::rowCount(const QModelIndex& /*parent*/) const { return 0; }
QVariant HistoryList::data(const QModelIndex& /*index*/, int /*role*/) const {
  return {};
}
QString HistoryList::title() const { return {}; }
QUrl HistoryList::source(int /*row*/) const { return {}; }
QString HistoryList::name(int /*row*/) const { return {}; }
int HistoryList::indexOf(const QUrl& /*source*/) const { return -1; }
QList<QUrl> HistoryList::sources() const { return {}; }
int HistoryList::relocate(const QUrl& /*from*/, const QUrl& /*to*/) {
  return 0;
}
void HistoryList::removeAt(const QUrl& /*url*/) {}
void HistoryList::remove(int /*row*/) {}
void HistoryList::clear() {}
void HistoryList::record(const QUrl& /*source*/, const QString& /*title*/) {}
void HistoryList::describe(const QUrl& /*source*/, const QString& /*title*/,
                           qint64 /*duration_ms*/, const QUrl& /*image*/) {}
void HistoryList::seed(const QList<SavedSeen>& /*entries*/) {}
void HistoryList::flush() {}
void HistoryList::factsChanged(const QList<QUrl>& /*sources*/) {}
void HistoryList::changed() {}

#include "moc_historylist.cpp"  // IWYU pragma: keep
