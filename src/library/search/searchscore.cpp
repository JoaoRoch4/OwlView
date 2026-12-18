// SPDX-License-Identifier: BSD-3-Clause

#include "searchscore.h"

#include <algorithm>
#include <utility>

namespace owl::library::search {

namespace {

using Candidate = owl::library::database::MediaDb::Candidate;

/** Whether term is the name of tag (or its start, for a `*` term). */
bool tagMeets(const owl::library::post::PostTag& tag, const Term& term) {
  if (!term.ns.isEmpty() && tag.ns != term.ns) return false;
  return term.prefix ? tag.name.startsWith(term.name, Qt::CaseInsensitive)
                     : tag.name.compare(term.name, Qt::CaseInsensitive) == 0;
}

/** Whether term is a piece of candidate's title. */
bool titleMeets(const Candidate& candidate, const Term& term) {
  return term.ns.isEmpty() &&
         candidate.title.contains(term.name, Qt::CaseInsensitive);
}

/** Whether candidate meets term, by its title or a tag. */
bool meets(const Candidate& candidate, const Term& term) {
  return titleMeets(candidate, term) ||
         std::ranges::any_of(candidate.tags,
                             [&term](const owl::library::post::PostTag& tag) {
                               return tagMeets(tag, term);
                             });
}

/** Whether a term of query meets candidate's title. */
bool byTitle(const Candidate& candidate, const SearchQuery& query) {
  const auto title = [&candidate](const Term& term) {
    return titleMeets(candidate, term);
  };
  return std::ranges::any_of(query.plain, title) ||
         std::ranges::any_of(query.anyOf, title);
}

}  // namespace

int pointsOf(const Candidate& candidate, const SearchQuery& query) {
  const auto met = [&candidate](const Term& term) {
    return meets(candidate, term);
  };
  return static_cast<int>(std::ranges::count_if(query.plain, met)) +
         (std::ranges::any_of(query.anyOf, met) ? 1 : 0);
}

bool excludesTitle(const QString& title, const SearchQuery& query) {
  return std::ranges::any_of(query.excluded, [&title](const Term& term) {
    return term.ns.isEmpty() && title.contains(term.name, Qt::CaseInsensitive);
  });
}

bool excludes(const Candidate& candidate, const SearchQuery& query) {
  if (excludesTitle(candidate.title, query)) return true;
  return std::ranges::any_of(query.excluded, [&candidate](const Term& term) {
    return std::ranges::any_of(candidate.tags,
                               [&term](const owl::library::post::PostTag& tag) {
                                 return tagMeets(tag, term);
                               });
  });
}

QList<Scored> ranked(
    const QList<Candidate>& candidates, const SearchQuery& query, int minTerms,
    const std::function<bool(const Candidate&, const Candidate&)>& tiebreak) {
  const int least = std::max(minTerms, 1);
  QList<Scored> scored;
  scored.reserve(candidates.size());
  for (const Candidate& candidate : candidates) {
    const int points = pointsOf(candidate, query);
    if (points < least || excludes(candidate, query)) continue;
    scored.append(Scored{candidate, points, byTitle(candidate, query)});
  }
  std::ranges::stable_sort(
      scored, [&tiebreak](const Scored& a, const Scored& b) {
        if (a.byTitle != b.byTitle) return a.byTitle;
        if (a.points != b.points) return a.points > b.points;
        return tiebreak && tiebreak(a.candidate, b.candidate);
      });
  return scored;
}

}  // namespace owl::library::search
