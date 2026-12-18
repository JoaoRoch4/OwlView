// SPDX-License-Identifier: BSD-3-Clause

#ifndef SAVEDSEARCHES_H
#define SAVEDSEARCHES_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QString>

#include "statefile.h"

namespace owl::library::search {

/**
 * A search of the Home as it is kept (savedSearch in QML): the bar's text,
 * the kind ("" every kind, "image", "video", "gif", "animated") and the
 * least terms a medium meets; not the order, which stays the sort menu's.
 */
struct SavedSearch {
  Q_GADGET
  QML_VALUE_TYPE(savedSearch)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QString text MEMBER text FINAL)
  Q_PROPERTY(QString kind MEMBER kind FINAL)
  Q_PROPERTY(int minTerms MEMBER minTerms FINAL)

 public:
  QString text;
  QString kind;
  int minTerms = 1;

  friend bool operator==(const SavedSearch&, const SavedSearch&) = default;
};

/**
 * The Home's recent searches (the last kRecent run, the newest first, none
 * twice) and its favourites (☆, the newest first), kept in `searches.json`
 * (StateFile: written off the GUI thread). A search is kept tidied (its
 * spaces collapsed, minTerms 1 at least, or 0 for a literal one); one that
 * looks for nothing (no term, every kind, one term) is not kept.
 */
class SavedSearches : public QObject {
  Q_OBJECT
  QML_ELEMENT
  /** The searches run lately, the newest first. */
  Q_PROPERTY(QList<owl::library::search::SavedSearch> recent READ recent NOTIFY
                 changed FINAL)
  /** The favourites, the newest first. */
  Q_PROPERTY(QList<owl::library::search::SavedSearch> favorites READ favorites
                 NOTIFY changed FINAL)
  /**
   * What ⌄ lists: the favourites, then the recent ones that aren't.
   */
  Q_PROPERTY(QList<owl::library::search::SavedSearch> listed READ listed NOTIFY
                 changed FINAL)
  /** The search the bar holds now (the Home binds its text and filters). */
  Q_PROPERTY(owl::library::search::SavedSearch current READ current WRITE
                 setCurrent NOTIFY currentChanged FINAL)
  /** Whether current looks for anything (☆ can keep it). */
  Q_PROPERTY(
      bool currentKeepable READ currentKeepable NOTIFY currentChanged FINAL)
  /** Whether current is a favourite (☆ lit). */
  Q_PROPERTY(
      bool currentFavorite READ currentFavorite NOTIFY currentChanged FINAL)

 public:
  /** The recent searches kept at most. */
  static constexpr int kRecent = 15;

  explicit SavedSearches(QObject* parent = nullptr);
  ~SavedSearches() override;
  SavedSearches(const SavedSearches&) = delete;
  SavedSearches& operator=(const SavedSearches&) = delete;

  QList<SavedSearch> recent() const { return recent_; }
  QList<SavedSearch> favorites() const { return favorites_; }
  QList<SavedSearch> listed() const;
  SavedSearch current() const { return current_; }
  void setCurrent(const SavedSearch& search);
  bool currentKeepable() const { return looksForAnything(tidied(current_)); }
  bool currentFavorite() const { return isFavorite(current_); }

  /** search was run: first among the recent ones. */
  Q_INVOKABLE void ran(const owl::library::search::SavedSearch& search);
  /** search a favourite if it wasn't, else no more one. */
  Q_INVOKABLE void toggleFavorite(
      const owl::library::search::SavedSearch& search);
  Q_INVOKABLE bool isFavorite(
      const owl::library::search::SavedSearch& search) const;
  /** current was run (Enter, a medium chosen, the search closed). */
  Q_INVOKABLE void ranCurrent() { ran(current_); }
  /** ☆: current a favourite, or no more one. */
  Q_INVOKABLE void toggleCurrent() { toggleFavorite(current_); }

  /** search as kept: its spaces collapsed, minTerms 0 (literal) or more. */
  static SavedSearch tidied(const SavedSearch& search);
  /** Whether search looks for anything (worth keeping). */
  static bool looksForAnything(const SavedSearch& search);

 signals:
  /** The recent searches or the favourites changed. */
  void changed();
  /** current changed, or whether it is a favourite. */
  void currentChanged();

 private:
  QList<SavedSearch> recent_;
  QList<SavedSearch> favorites_;
  SavedSearch current_;
  owl::core::StateFile state_; /**< Last: it goes first, writing the rest. */
};

}  // namespace owl::library::search

#endif  // SAVEDSEARCHES_H
