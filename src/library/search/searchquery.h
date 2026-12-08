// SPDX-License-Identifier: BSD-3-Clause

#ifndef SEARCHQUERY_H
#define SEARCHQUERY_H

#include <QList>
#include <QString>

namespace owl::library::search {

/**
 * One term of a search, as typed: a tag's name, or a piece of a title.
 * Lower case; the namespace apart when it is one of the tags' (creator,
 * series, character, meta, rating).
 */
struct Term {
  QString ns;          /**< "" for a term with no namespace. */
  QString name;        /**< Without the namespace and the ending `*`. */
  bool prefix = false; /**< It ended in `*`: a tag that starts so. */
  bool operator==(const Term&) const = default;
};

/**
 * The search bar's text, read into terms (the Image Board Helper's
 * operators, docs/superpowers/specs/2026-12-08-pesquisa-por-tags-design.md):
 * a word is a term, `-word` excludes a tag, the `~word`s together are one
 * term met by any of them, and `word*` is a tag's prefix.
 */
struct SearchQuery {
  QList<Term> plain;    /**< Each one point. */
  QList<Term> excluded; /**< The `-` ones: never on a title. */
  QList<Term> anyOf;    /**< The `~` ones, together one point. */

  /** Reads text; spaces repeated or around are nothing. */
  static SearchQuery parse(const QString& text);
  /** Whether there is a term to look for: exclusions alone are none. */
  bool isSearch() const;
  /** How many points a medium that meets them all scores. */
  int termCount() const;
  bool operator==(const SearchQuery&) const = default;
};

/** The term being typed, the last, as the suggestions read it. */
struct Typed {
  QString word;   /**< Without its `-`/`~` and the ending `*`. */
  QString prefix; /**< "-", "~" or "". */
  bool operator==(const Typed&) const = default;
};

/**
 * The word at the end of text (none after a space), as the Image Board
 * Helper's suggest.ts reads it.
 */
Typed typedWord(const QString& text);
/**
 * text with the word at its end given for tag, its `-`/`~` kept, and a
 * space after: a suggestion picked.
 */
QString replaceTypedWord(const QString& text, const QString& tag);

}  // namespace owl::library::search

#endif  // SEARCHQUERY_H
