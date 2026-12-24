// SPDX-License-Identifier: BSD-3-Clause

#ifndef HOMESTREAM_H
#define HOMESTREAM_H

#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QSet>
#include <QUrl>

#include "homeitems.h"

namespace owl::library::home {

/**
 * A home screen list that grows as it is scrolled (the user's "scroll
 * infinito", 2026-10-25): it holds the whole list, already in order, and
 * shows it a page at a time; more() adds the next page as the view nears
 * its end. Its rows are media (the role item, a homeItem) or folders (the
 * role folder, a homeFolder). A new list with the same entries in the same
 * order only changes the rows that changed (a length or a shape learnt
 * later), so the view keeps its place; another order starts again at one
 * page (the view goes back to the top).
 */
class HomeStream : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("HomeFeed makes them")
  /** The entries in all, shown or not. */
  Q_PROPERTY(int total READ total NOTIFY totalChanged FINAL)
  /** Whether more() has any left to show. */
  Q_PROPERTY(bool hasMore READ hasMore NOTIFY countChanged FINAL)
  Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

 public:
  enum Role { kItemRole = Qt::UserRole + 1, kFolderRole, kAspectRole };

  /** Entries shown at first, and added by each more(). */
  static constexpr int kPage = 24;

  explicit HomeStream(QObject* parent = nullptr);

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  int total() const;
  int count() const { return shown_; }
  bool hasMore() const { return shown_ < total(); }

  /** The whole list, in order; media or folders, one or the other. */
  void setItems(const QList<HomeItem>& items);
  void setFolders(const QList<HomeFolder>& folders);

  /** The next page; nothing when all show. */
  Q_INVOKABLE void more();
  /**
   * The rows of sources made again with change, in place (shown or not);
   * dataChanged for those shown. What a stream holds is the whole list, so
   * a fact learnt for a few tiles must not make them all again (the user,
   * 2026-12-14: "os engasgos que o app da").
   */
  void updateItems(const QSet<QUrl>& sources,
                   HomeItem (*change)(const HomeItem&));
  /** The sources of the entries shown (media), or the folders' urls. */
  QList<QUrl> shownSources() const;
  /**
   * The sources of every media in the list, shown or not yet (a page): a
   * search's results to play through or keep as a playlist (the user,
   * 2026-12-18).
   */
  Q_INVOKABLE QList<QUrl> allSources() const;
  /**
   * The same, the pictures and the videos only: what the player goes through,
   * one swipe after another (StagePager), from one opened here.
   */
  Q_INVOKABLE QList<QUrl> viewableSources() const;

 signals:
  void countChanged();
  void totalChanged();

 private:
  /**
   * The new list's keys against those held: the same order updates in
   * place, another starts again at one page.
   */
  template <typename T>
  void replace(QList<T>& held, const QList<T>& next);

  QList<HomeItem> items_;
  QList<HomeFolder> folders_;
  int shown_ = 0;
};

}  // namespace owl::library::home

#endif  // HOMESTREAM_H
