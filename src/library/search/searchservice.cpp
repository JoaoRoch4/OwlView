// SPDX-License-Identifier: BSD-3-Clause

#include "searchservice.h"

#include <owl/external/qt/async/thread.h>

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
  owl::external::qt::async::start(
      pool_, "search", [this, db, text, kind, minTerms, generation] {
        const SearchQuery query = SearchQuery::forMode(text, minTerms);
        QList<Scored> results =
            query.isSearch() ? ranked(db->candidates(query, kind, kLimit),
                                      query, minTerms, {})
                             : QList<Scored>();
        QStringList excluded = db->pathsTagged(query.excluded);
        // Back to the GUI thread; dropped there if this object is gone (the
        // destructor waits for this function, not for the event posted).
        QMetaObject::invokeMethod(
            this,
            [this, generation, results = std::move(results),
             excluded = std::move(excluded)] {
              publish(generation, results, excluded);
            },
            Qt::QueuedConnection);
      });
}

void SearchService::cancel() {
  ++generation_;
  pool_.clear();
}

void SearchService::publish(int generation, const QList<Scored>& results,
                            const QStringList& excluded) {
  if (generation != generation_) return;
  emit found(results, excluded);
}

}  // namespace owl::library::search

#include "moc_searchservice.cpp"  // IWYU pragma: keep
