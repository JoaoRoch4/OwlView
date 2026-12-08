// SPDX-License-Identifier: BSD-3-Clause

#include "searchservice.h"

#include <QMetaObject>
#include <utility>

#include "mediadb.h"
#include "searchquery.h"

namespace owl::library::search {

SearchService::SearchService(QObject* parent) : QObject(parent) {
  // One search at a time: the one running finishes, the ones still waiting
  // are dropped when a newer one comes (QThreadPool::clear()).
  pool_.setMaxThreadCount(1);
}

SearchService::~SearchService() {
  pool_.clear();
  pool_.waitForDone();
}

void SearchService::search(const QString& text, const QString& kind,
                           int minTerms) {
  const int generation = ++generation_;
  pool_.clear();
  // Read here, on the GUI thread, where main() made it.
  const owl::library::database::MediaDb* db =
      owl::library::database::MediaDb::instance();
  if (!db) return;
  pool_.start([this, db, text, kind, minTerms, generation] {
    const SearchQuery query = SearchQuery::parse(text);
    QList<Scored> results =
        ranked(db->candidates(query, kind, kLimit), query, minTerms, {});
    // Back to the GUI thread; dropped there if this object is gone (the
    // destructor waits for this function, not for the event posted).
    QMetaObject::invokeMethod(
        this,
        [this, generation, results = std::move(results)] {
          publish(generation, results);
        },
        Qt::QueuedConnection);
  });
}

void SearchService::cancel() {
  ++generation_;
  pool_.clear();
}

void SearchService::publish(int generation, const QList<Scored>& results) {
  if (generation != generation_) return;
  emit found(results);
}

}  // namespace owl::library::search

#include "moc_searchservice.cpp"  // IWYU pragma: keep
