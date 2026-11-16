// SPDX-License-Identifier: BSD-3-Clause

#include "onlinelist.h"

// Stubs until the test has failed.
OnlineList::OnlineList(QObject* parent)
    : MediaList(parent), state_(QStringLiteral("online.json")) {}
int OnlineList::rowCount(const QModelIndex& /*parent*/) const { return 0; }
QVariant OnlineList::data(const QModelIndex& /*index*/, int /*role*/) const {
  return {};
}
QString OnlineList::title() const { return {}; }
QUrl OnlineList::source(int /*row*/) const { return {}; }
QString OnlineList::name(int /*row*/) const { return {}; }
int OnlineList::indexOf(const QUrl& /*source*/) const { return -1; }
QList<QUrl> OnlineList::sources() const { return {}; }
int OnlineList::relocate(const QUrl& /*from*/, const QUrl& /*to*/) { return 0; }
void OnlineList::removeAt(const QUrl& /*url*/) {}
void OnlineList::remove(int /*row*/) {}
void OnlineList::record(const QUrl& /*source*/, const QString& /*title*/) {}
void OnlineList::describe(const QUrl& /*source*/, const QString& /*title*/,
                          qint64 /*duration_ms*/, const QUrl& /*image*/) {}
void OnlineList::seed(const QList<SavedSeen>& /*entries*/) {}
void OnlineList::flush() {}
void OnlineList::factsChanged(const QList<QUrl>& /*sources*/) {}
void OnlineList::changed() {}

#include "moc_onlinelist.cpp"  // IWYU pragma: keep
