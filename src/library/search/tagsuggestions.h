// SPDX-License-Identifier: BSD-3-Clause

#ifndef TAGSUGGESTIONS_H
#define TAGSUGGESTIONS_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThreadPool>
#include <QTimer>
#include <memory>

namespace owl::library::search {

/**
 * A tag the search bar suggests, as QML reads it (tagHint): the name as the
 * board writes it (QML shows the `_` as a space), its namespace ("" for a
 * general tag) and how many media have it.
 */
struct TagHint {
  Q_GADGET
  QML_VALUE_TYPE(tagHint)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QString name MEMBER name FINAL)
  Q_PROPERTY(QString ns MEMBER ns FINAL)
  Q_PROPERTY(int uses MEMBER uses FINAL)

 public:
  QString name;
  QString ns;
  int uses = 0;

  friend bool operator==(const TagHint&, const TagHint&) = default;
};

/**
 * The tags a search bar suggests for the word being typed (typedWord(), as
 * the Image Board Helper's suggest.ts: from 2 letters, 200 ms after the
 * typing stops), the 10 most used whose name starts so. Over the whole
 * database (MediaDb::suggestions()), or over a scope's media alone, counted
 * among them (MediaDb::tagsOf(), read once per scope). Read away from the
 * GUI thread, on a pool of its own that the destructor waits for (it reads
 * the MediaDb); an answer for a word no longer typed is dropped (a
 * generation number, as SearchService's).
 */
class TagSuggestions : public QObject {
  Q_OBJECT
  QML_ELEMENT
  /** The search bar's whole text. */
  Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged FINAL)
  /** The suggestions for its last word, the most used first. */
  Q_PROPERTY(QList<owl::library::search::TagHint> hints READ hints NOTIFY
                 hintsChanged FINAL)
  /**
   * The paths of the media the bar searches (a drawer's list), the counts
   * theirs; empty for the whole database (the Home).
   */
  Q_PROPERTY(
      QStringList scope READ scope WRITE setScope NOTIFY scopeChanged FINAL)
  /**
   * Whether the bar searches a scope (a drawer's list) and not the whole
   * database: an empty scope then suggests nothing (a list of links alone
   * has no tags), where the Home's empty scope is every medium.
   */
  Q_PROPERTY(bool scoped READ scoped WRITE setScoped NOTIFY scopeChanged FINAL)

 public:
  /** The word needs this many letters before anything is suggested. */
  static constexpr int kMinLetters = 2;
  /** At most this many suggestions. */
  static constexpr int kMaxHints = 10;
  /** The typing stops this long before the database is asked. */
  static constexpr int kDelayMs = 200;

  explicit TagSuggestions(QObject* parent = nullptr);
  ~TagSuggestions() override;
  TagSuggestions(const TagSuggestions&) = delete;
  TagSuggestions& operator=(const TagSuggestions&) = delete;

  QString text() const { return text_; }
  void setText(const QString& text);
  QList<TagHint> hints() const { return hints_; }
  QStringList scope() const { return scope_; }
  void setScope(const QStringList& scope);
  bool scoped() const { return scoped_; }
  void setScoped(bool scoped);

  /**
   * The bar's new text with hints' index-th picked: the word being typed
   * given for the tag's name, its `-`/`~` kept, and a space after; the
   * text as it is for an index out of range.
   */
  Q_INVOKABLE QString pick(int index) const;

 signals:
  void textChanged();
  void hintsChanged();
  void scopeChanged();

 private:
  /** Every tag of a scope's media, with its count there. */
  using ScopeTags = std::shared_ptr<const QList<TagHint>>;
  /** The scope changed: the word typed asked again, after the delay. */
  void askAgain();
  /** The word typed now asked of the database (the timer's end). */
  void ask();
  /** An answer, back on the GUI thread; an old one is dropped. */
  void publish(int generation, int scope_generation,
               const QList<TagHint>& hints, const ScopeTags& scope_tags);
  void setHints(const QList<TagHint>& hints);

  QString text_;
  QStringList scope_;
  bool scoped_ = false;
  QList<TagHint> hints_;
  QTimer delay_;
  QThreadPool pool_;
  int generation_ = 0;       /**< The newest word's; only its answer counts. */
  int scope_generation_ = 0; /**< The scope's; its tags kept are for it. */
  ScopeTags scope_tags_;     /**< The scope's, once read; null until then. */
};

}  // namespace owl::library::search

#endif  // TAGSUGGESTIONS_H
