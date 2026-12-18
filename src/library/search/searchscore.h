// SPDX-License-Identifier: BSD-3-Clause

#ifndef SEARCHSCORE_H
#define SEARCHSCORE_H

#include <QList>
#include <functional>

#include "mediadb.h"
#include "searchquery.h"

namespace owl::library::search {

/** A medium the search found, with its points. */
struct Scored {
  owl::library::database::MediaDb::Candidate candidate;
  int points = 0;       /**< How many of the query's terms it meets. */
  bool byTitle = false; /**< A term met its title: the first group. */
};

/**
 * How many of query's terms candidate meets (the user's call: "quantos
 * termos ela atende"), each by its title (a piece of it, any case; never a
 * namespace's term) or by one of its tags (the whole name, or its start for
 * a term with `*`, of the term's namespace when it has one). The `~` terms
 * together are one point, met by any of them.
 */
int pointsOf(const owl::library::database::MediaDb::Candidate& candidate,
             const SearchQuery& query);

/**
 * Whether query excludes candidate: a `-` term names one of its tags, or,
 * with no namespace, is a piece of its title (the user, 2026-12-18:
 * "-car não pode aparecer mesmo no modo apenas um termo"). The database
 * leaves these out of its candidates; a list's search, which reads its
 * tags in memory, asks here.
 */
bool excludes(const owl::library::database::MediaDb::Candidate& candidate,
              const SearchQuery& query);
/** Whether a `-` term of query with no namespace is a piece of title. */
bool excludesTitle(const QString& title, const SearchQuery& query);

/**
 * candidates in the search's order: those a term met by the title first,
 * then those met by tags alone; within each, more points first, and
 * tiebreak (the Home's sort menu: whether the first goes before the
 * second) between equals. Those with fewer than minTerms points (at least
 * one) are left out, and those query excludes.
 */
QList<Scored> ranked(
    const QList<owl::library::database::MediaDb::Candidate>& candidates,
    const SearchQuery& query, int minTerms,
    const std::function<
        bool(const owl::library::database::MediaDb::Candidate&,
             const owl::library::database::MediaDb::Candidate&)>& tiebreak);

}  // namespace owl::library::search

#endif  // SEARCHSCORE_H
