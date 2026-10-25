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

#include "playlistmodel.h"

// The playlist as its panel shows it while searching: the entries whose name
// (a link's title) holds the text, in any case, in the playlist's order. Each
// row still knows its place in the playlist (role playlistRow), which is what
// the panel passes on for play, remove and move.
class PlaylistSearch : public QSortFilterProxyModel {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(PlaylistModel* playlist READ playlist WRITE setPlaylist NOTIFY
                 playlistChanged FINAL)
  Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged FINAL)

 public:
  enum Role { kPlaylistRowRole = Qt::UserRole + 100 };

  explicit PlaylistSearch(QObject* parent = nullptr);

  PlaylistModel* playlist() const { return playlist_; }
  void setPlaylist(PlaylistModel* playlist);
  QString text() const { return text_; }
  void setText(const QString& text);

  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

 signals:
  void playlistChanged();
  void textChanged();

 protected:
  bool filterAcceptsRow(int source_row,
                        const QModelIndex& source_parent) const override;

 private:
  QPointer<PlaylistModel> playlist_;
  QString text_;
};

#endif  // PLAYLISTSEARCH_H
