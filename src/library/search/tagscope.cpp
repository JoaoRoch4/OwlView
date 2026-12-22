// SPDX-License-Identifier: BSD-3-Clause

#include "tagscope.h"

#include <owl/external/qt/async/thread.h>

#include <QMetaObject>
#include <algorithm>
#include <utility>

#include "mediadb.h"
#include "searchscore.h"

namespace owl::library::search {

TagScope::TagScope(QObject* parent) : QObject(parent) {
  // One read at a time; those still waiting are dropped by newer paths.
  pool_.setMaxThreadCount(1);
}

TagScope::~TagScope() {
  pool_.clear();
  pool_.waitForDone();
}

void TagScope::setPaths(const QStringList& paths) {
  if (paths == paths_ && (ready_ || generation_ > 0)) return;
  const bool changed = paths != paths_;
  paths_ = paths;
  if (changed) emit pathsChanged();
  const int generation = ++generation_;
  pool_.clear();
  // Read here, on the GUI thread, where main() made it.
  const owl::library::database::MediaDb* db =
      owl::library::database::MediaDb::instance();
  if (!db || paths.isEmpty()) {
    publish(generation, {});
    return;
  }
  owl::external::qt::async::start(
      pool_, "tag scope", [this, db, paths, generation] {
        Tags tags = db->tagsOf(paths);
        // Back to the GUI thread; dropped there if this object is gone (the
        // destructor waits for this function, not for the event posted).
        QMetaObject::invokeMethod(
            this,
            [this, generation, tags = std::move(tags)] {
              publish(generation, tags);
            },
            Qt::QueuedConnection);
      });
}

void TagScope::publish(int generation, const Tags& tags) {
  if (generation != generation_) return;
  tags_ = tags;
  names_.clear();
  for (const QList<owl::library::post::PostTag>& ones : std::as_const(tags_)) {
    for (const owl::library::post::PostTag& tag : ones) {
      names_.insert(tag.name.toLower());
    }
  }
  ready_ = true;
  emit tagsChanged();
}

bool TagScope::wants(const SearchQuery& query) const {
  if (!query.excluded.isEmpty() || !query.anyOf.isEmpty()) return true;
  return std::ranges::any_of(query.plain, [this](const Term& term) {
    return term.prefix || !term.ns.isEmpty() || names_.contains(term.name);
  });
}

bool TagScope::matches(const QString& path, const QString& title,
                       const SearchQuery& query, int minTerms) const {
  owl::library::database::MediaDb::Candidate medium;
  medium.path = path;
  medium.title = title;
  medium.tags = tags_.value(path);
  return !excludes(medium, query) && pointsOf(medium, query) >= minTerms;
}

}  // namespace owl::library::search

#include "moc_tagscope.cpp"  // IWYU pragma: keep
