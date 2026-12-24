// SPDX-License-Identifier: BSD-3-Clause

#ifndef SEARCHQUERY_H
#define SEARCHQUERY_H

#include <QList>
#include <QString>
#include <QStringList>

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
  /**
   * The minTerms that means "literal" (the Home's terms menu; the user,
   * 2026-12-18: "o modo literal, que é pesquisar exatamente como está na
   * barra"): the bar's text is one term, as typed, the `-` words apart.
   */
  static constexpr int kLiteral = 0;

  QList<Term> plain;    /**< Each one point. */
  QList<Term> excluded; /**< The `-` ones: never on a title. */
  QList<Term> anyOf;    /**< The `~` ones, together one point. */

  /** Reads text; spaces repeated or around are nothing. */
  static SearchQuery parse(const QString& text);
  /**
   * text as one term, exactly as typed (lower case, spaces collapsed),
   * with no operator read but `-`: its `-` words still exclude (the user,
   * 2026-12-18: "o - deve ocultar tudo").
   */
  static SearchQuery literal(const QString& text);
  /** literal() when minTerms is kLiteral, else parse(). */
  static SearchQuery forMode(const QString& text, int minTerms);
  /**
   * The text the names are searched for: text without its `-` words
   * (spaces collapsed, any case).
   */
  static QString phraseOf(const QString& text);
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
/**
 * The bar's text that looks for all of tags, each as the info window shows it
 * ("solo", "creator:some_artist"): its spaces as `_`, a term being a word.
 */
QString textForTags(const QStringList& tags);

}  // namespace owl::library::search

#endif  // SEARCHQUERY_H
