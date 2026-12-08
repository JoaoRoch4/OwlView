// SPDX-License-Identifier: BSD-3-Clause

#include "savedsearches.h"

#include <QByteArray>
#include <rfl/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "searchquery.h"

namespace owl::library::search {

namespace {

/** A search as `searches.json` holds it. */
struct StoredSearch {
  std::string text;
  std::string kind;
  int min_terms = 1;
};

/** The file: the recent searches and the favourites, the newest first. */
struct StoredSearches {
  int version = 1;
  std::vector<StoredSearch> recent;
  std::vector<StoredSearch> favorites;
};

std::vector<StoredSearch> storedOf(const QList<SavedSearch>& searches) {
  std::vector<StoredSearch> stored;
  stored.reserve(static_cast<size_t>(searches.size()));
  for (const SavedSearch& search : searches) {
    stored.push_back({search.text.toStdString(), search.kind.toStdString(),
                      search.minTerms});
  }
  return stored;
}

/** What was read, tidied; any that looks for nothing or repeats left out. */
QList<SavedSearch> searchesOf(const std::vector<StoredSearch>& stored,
                              qsizetype most) {
  QList<SavedSearch> searches;
  for (const StoredSearch& one : stored) {
    const SavedSearch search = SavedSearches::tidied(
        {QString::fromStdString(one.text), QString::fromStdString(one.kind),
         one.min_terms});
    if (searches.size() >= most) break;
    if (!SavedSearches::looksForAnything(search) || searches.contains(search)) {
      continue;
    }
    searches.append(search);
  }
  return searches;
}

}  // namespace

SavedSearches::SavedSearches(QObject* parent)
    : QObject(parent), state_(QStringLiteral("searches.json")) {
  if (state_.exists()) {
    auto read = rfl::json::read<StoredSearches, rfl::DefaultIfMissing>(
        state_.load().toStdString());
    if (read) {
      recent_ = searchesOf(read->recent, kRecent);
      favorites_ = searchesOf(read->favorites, read->favorites.size());
    } else {
      state_.setAside();
    }
  }
  // A copy on the GUI thread; the JSON is made on the writing thread.
  state_.setSnapshot([this] {
    StoredSearches state;
    state.recent = storedOf(recent_);
    state.favorites = storedOf(favorites_);
    return owl::core::StateFile::Serializer([state = std::move(state)] {
      return QByteArray::fromStdString(rfl::json::write(state));
    });
  });
}

SavedSearches::~SavedSearches() = default;

QList<SavedSearch> SavedSearches::listed() const {
  QList<SavedSearch> all = favorites_;
  for (const SavedSearch& search : recent_) {
    if (!favorites_.contains(search)) all.append(search);
  }
  return all;
}

void SavedSearches::setCurrent(const SavedSearch& search) {
  if (current_ == search) return;
  current_ = search;
  emit currentChanged();
}

void SavedSearches::ran(const SavedSearch& search) {
  const SavedSearch kept = tidied(search);
  if (!looksForAnything(kept)) return;
  if (!recent_.isEmpty() && recent_.first() == kept) return;
  recent_.removeAll(kept);
  recent_.prepend(kept);
  if (recent_.size() > kRecent) recent_.resize(kRecent);
  state_.markDirty();
  emit changed();
}

void SavedSearches::toggleFavorite(const SavedSearch& search) {
  const SavedSearch kept = tidied(search);
  if (favorites_.removeAll(kept) == 0) {
    if (!looksForAnything(kept)) return;
    favorites_.prepend(kept);
  }
  state_.markDirty();
  emit changed();
  emit currentChanged();
}

bool SavedSearches::isFavorite(const SavedSearch& search) const {
  return favorites_.contains(tidied(search));
}

SavedSearch SavedSearches::tidied(const SavedSearch& search) {
  return {search.text.simplified(), search.kind,
          search.minTerms < 1 ? 1 : search.minTerms};
}

bool SavedSearches::looksForAnything(const SavedSearch& search) {
  return SearchQuery::parse(search.text).isSearch() || !search.kind.isEmpty() ||
         search.minTerms > 1;
}

}  // namespace owl::library::search

#include "moc_savedsearches.cpp"  // IWYU pragma: keep
