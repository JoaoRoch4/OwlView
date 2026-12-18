// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLAYLISTSEARCH_H
#define PLAYLISTSEARCH_H

#include <qqmlregistration.h>

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QModelIndex>
#include <QPointer>
#include <QSortFilterProxyModel>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariant>
#include <optional>

#include "entryorder.h"
#include "medialist.h"
#include "reorderable.h"
#include "searchquery.h"
#include "tagscope.h"

namespace owl::library::playlist {

/**
 * A list as the drawer shows it (a playlist, the history, the online list,
 * the device's videos): the entries whose name (a link's title) holds the
 * search's text, in any case, or, when the text has an operator or names a
 * tag of the list's media (TagScope), those meeting all its terms by the
 * name or their tags and none of its `-` tags; in the list's order or, for
 * a fixed list
 * (orderKey), the order chosen in the sort menu, kept per list (the user's
 * request of 2026-11-18). Each row still knows its place in the list (role
 * listRow), which is what the drawer passes on for play, remove and move.
 */
class PlaylistSearch : public QSortFilterProxyModel,
                       public owl::library::Reorderable {
  Q_OBJECT
  QML_ELEMENT
  Q_INTERFACES(owl::library::Reorderable)
  Q_PROPERTY(owl::library::MediaList* list READ list WRITE setList NOTIFY
                 listChanged FINAL)
  Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged FINAL)
  /**
   * The fixed list on show ("history", "online", "device"); empty for a
   * playlist, which sorts itself (PlaylistModel::sort). The list's order is
   * kept in the settings under `listOrder/<key>`.
   */
  Q_PROPERTY(QString orderKey READ orderKey WRITE setOrderKey NOTIFY
                 orderChanged FINAL)
  /** Whether an order was chosen; else the list's own (newest first). */
  Q_PROPERTY(bool ordered READ ordered NOTIFY orderChanged FINAL)
  /**
   * The paths of the list's files the search looks among (read while there
   * is a search): the bar's tag suggestions count among them.
   */
  Q_PROPERTY(
      QStringList scopePaths READ scopePaths NOTIFY scopePathsChanged FINAL)

 public:
  enum Role { kListRowRole = Qt::UserRole + 100 };

  explicit PlaylistSearch(QObject* parent = nullptr);

  owl::library::MediaList* list() const { return list_; }
  void setList(owl::library::MediaList* list);
  QString text() const { return text_; }
  void setText(const QString& text);
  QString orderKey() const { return order_key_; }
  void setOrderKey(const QString& key);
  bool ordered() const { return sort_key_.has_value(); }
  QStringList scopePaths() const { return scope_.paths(); }

  /** The order chosen for the list on show, kept; nothing without orderKey. */
  Q_INVOKABLE void sortBy(owl::library::MediaList::SortKey key, bool ascending);
  /** The list's own order again ("Newest first"), forgotten. */
  Q_INVOKABLE void ownOrder();
  /**
   * The whole list's sources in the order shown, the search aside: what
   * plays next follows it.
   */
  Q_INVOKABLE QList<QUrl> orderedSources() const;
  /**
   * The search's results in the order shown (the user, 2026-12-18: a swipe
   * after a tapped result goes to the next result, not on in the playlist;
   * and the results can become a playlist).
   */
  Q_INVOKABLE QList<QUrl> shownSources() const;

  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  /**
   * The masonry's drag (Reorderable): a list whose order is the user's,
   * with every entry on show (no search, no order chosen).
   */
  bool canReorder() const override;
  /** Moves the entry shown at from to to, in the list itself. */
  void move(int from, int to) override;

 signals:
  void listChanged();
  void textChanged();
  void orderChanged();
  void scopePathsChanged();

 protected:
  bool filterAcceptsRow(int source_row,
                        const QModelIndex& source_parent) const override;
  bool lessThan(const QModelIndex& left,
                const QModelIndex& right) const override;

 private:
  /** The list's row as the order compares it. */
  owl::library::OrderFacts factsAt(int row) const;
  /** Sorts by the order chosen, or back to the list's. */
  void applyOrder();
  /** The order chosen, kept under orderKey (or removed). */
  void saveOrder() const;
  /**
   * The list changed: the scope's paths again, if a search needs them (else
   * at the next search).
   */
  void listEdited();
  /** The scope from the list's files, while there is a search. */
  void updateScope();
  /** The search by tags or by the name, and the rows filtered again. */
  void filterAgain();

  QPointer<owl::library::MediaList> list_;
  QList<QMetaObject::Connection> list_edits_; /**< listEdited()'s. */
  QString text_;
  owl::library::search::SearchQuery query_; /**< text_, read. */
  owl::library::search::TagScope scope_;    /**< The list's files' tags. */
  bool scope_stale_ = true; /**< The list changed since the scope was read. */
  bool by_tags_ = false;    /**< scope_.wants(query_): filterAcceptsRow's. */
  /**
   * What each file said when the order was picked (fileFacts), by source:
   * read once, not at every comparison. Emptied when an order is picked or
   * the list changes.
   */
  mutable QHash<QUrl, owl::library::FileFacts> files_;
  QString order_key_;
  std::optional<owl::library::MediaList::SortKey> sort_key_;
  bool ascending_ = true;
  /** ByRandom's seed: drawn by each "Scramble", saved with the order. */
  quint32 seed_ = 0;
};

}  // namespace owl::library::playlist

#endif  // PLAYLISTSEARCH_H
