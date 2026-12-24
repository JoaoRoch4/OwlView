// SPDX-License-Identifier: BSD-3-Clause

#include "searchquery.h"

#include <QLatin1StringView>
#include <QStringList>
#include <algorithm>
#include <array>

namespace owl::library::search {

namespace {

/**
 * The tags' namespaces (the design of 2026-11-25): a word that starts with
 * one and a colon names a tag of it. Any other colon is part of the name
 * (re:zero).
 */
constexpr std::array kNamespaces = {
    QLatin1StringView("creator"), QLatin1StringView("series"),
    QLatin1StringView("character"), QLatin1StringView("meta"),
    QLatin1StringView("rating")};

/** word as a term: its namespace apart, its ending `*` read. */
Term termOf(QString word) {
  Term term;
  if (word.endsWith(QLatin1Char('*'))) {
    term.prefix = true;
    while (word.endsWith(QLatin1Char('*'))) word.chop(1);
  }
  if (const qsizetype colon = word.indexOf(QLatin1Char(':')); colon > 0) {
    const QString ns = word.left(colon);
    if (std::ranges::find(kNamespaces, ns) != kNamespaces.end()) {
      term.ns = ns;
      word = word.mid(colon + 1);
    }
  }
  term.name = word;
  return term;
}

}  // namespace

SearchQuery SearchQuery::parse(const QString& text) {
  SearchQuery query;
  for (const QString& token :
       text.toLower().split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
    const QChar first = token.front();
    // Which list a word goes to, by its first letter.
    QList<Term>* const list = first == u'-'   ? &query.excluded
                              : first == u'~' ? &query.anyOf
                                              : &query.plain;
    const Term term =
        termOf(list == &query.plain ? token : token.mid(1).trimmed());
    if (!term.name.isEmpty()) list->append(term);
  }
  return query;
}

QString SearchQuery::phraseOf(const QString& text) {
  QStringList words;
  for (const QString& token :
       text.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
    if (!token.startsWith(QLatin1Char('-'))) words.append(token);
  }
  return words.join(QLatin1Char(' '));
}

SearchQuery SearchQuery::literal(const QString& text) {
  SearchQuery query;
  query.excluded = parse(text).excluded;
  const QString phrase = phraseOf(text).toLower();
  if (!phrase.isEmpty()) query.plain.append(Term{QString(), phrase, false});
  return query;
}

SearchQuery SearchQuery::forMode(const QString& text, int minTerms) {
  return minTerms == kLiteral ? literal(text) : parse(text);
}

bool SearchQuery::isSearch() const { return termCount() > 0; }

int SearchQuery::termCount() const {
  return static_cast<int>(plain.size()) + (anyOf.isEmpty() ? 0 : 1);
}

Typed typedWord(const QString& text) {
  const qsizetype space = text.lastIndexOf(QLatin1Char(' '));
  QString word = text.mid(space + 1);
  Typed typed;
  if (word.startsWith(QLatin1Char('-')) || word.startsWith(QLatin1Char('~'))) {
    typed.prefix = word.left(1);
    word = word.mid(1);
  }
  while (word.endsWith(QLatin1Char('*'))) word.chop(1);
  typed.word = word;
  return typed;
}

QString replaceTypedWord(const QString& text, const QString& tag) {
  const qsizetype space = text.lastIndexOf(QLatin1Char(' '));
  return text.left(space + 1) + typedWord(text).prefix + tag + QLatin1Char(' ');
}

QString textForTags(const QStringList& tags) {
  QStringList words;
  for (const QString& tag : tags) {
    const QString word = tag.simplified().replace(u' ', u'_');
    if (!word.isEmpty() && !words.contains(word)) words.append(word);
  }
  return words.join(u' ');
}

}  // namespace owl::library::search
