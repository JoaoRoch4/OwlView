// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLAYLISTSEARCH_H
#define PLAYLISTSEARCH_H

#include <qqmlregistration.h>

#include <QByteArray>
#include <QHash>
#include <QModelIndex>
#include <QPointer>
#include <QSortFilterProxyModel>
#include <QString>
#include <QVariant>

#include "medialist.h"

// A list as the drawer shows it while searching (a playlist, the history, the
// online list): the entries whose name (a link's title) holds the text, in
// any case, in the list's order. Each row still knows its place in the list
// (role listRow), which is what the drawer passes on for play, remove and
// move.
class PlaylistSearch : public QSortFilterProxyModel {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(MediaList* list READ list WRITE setList NOTIFY listChanged FINAL)
  Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged FINAL)

 public:
  enum Role { kListRowRole = Qt::UserRole + 100 };

  explicit PlaylistSearch(QObject* parent = nullptr);

  MediaList* list() const { return list_; }
  void setList(MediaList* list);
  QString text() const { return text_; }
  void setText(const QString& text);

  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

 signals:
  void listChanged();
  void textChanged();

 protected:
  bool filterAcceptsRow(int source_row,
                        const QModelIndex& source_parent) const override;

 private:
  QPointer<MediaList> list_;
  QString text_;
};

#endif  // PLAYLISTSEARCH_H
