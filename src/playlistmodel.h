// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLAYLISTMODEL_H
#define PLAYLISTMODEL_H

#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QSettings>
#include <QString>
#include <QUrl>

#include "thumbnailer.h"

// The playlist: its entries (local files and links) and the current one,
// saved across runs (QSettings) at every change, with each entry's name,
// thumbnail and duration (made in the background by Thumbnailer), and the
// rules for what plays next with shuffle and loop. QML only shows it and
// passes the user's taps on.
class PlaylistModel : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(int count READ count NOTIFY countChanged)
  Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY
                 currentIndexChanged)
  Q_PROPERTY(bool shuffle MEMBER shuffle_ NOTIFY shuffleChanged)
  Q_PROPERTY(bool loop MEMBER loop_ NOTIFY loopChanged)

 public:
  enum Role {
    kSourceRole = Qt::UserRole + 1,
    kNameRole,
    kIsMovieRole,
    kThumbnailRole,  // A file URL, or empty while there is none.
    kDurationRole,   // In ms; -1 while unknown.
  };

  // Comes back with the saved entries.
  explicit PlaylistModel(QObject* parent = nullptr);

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  int count() const { return static_cast<int>(entries_.size()); }
  int currentIndex() const { return current_; }
  void setCurrentIndex(int index);

  // Appends sources; returns the first new index, or -1 for none.
  Q_INVOKABLE int append(const QList<QUrl>& sources);
  // Inserts source right after the current entry; returns its index.
  Q_INVOKABLE int insertAfterCurrent(const QUrl& source);
  Q_INVOKABLE void remove(int index);
  // Empties the list (the playlist panel's bin); the player stops.
  Q_INVOKABLE void clear();
  // Puts the entries in order (the playlist panel's sort menu); the current
  // entry stays current.
  // Not kByName: QML only reaches enum values that start with a capital.
  enum SortKey { ByName, ByDuration };
  Q_ENUM(SortKey)
  Q_INVOKABLE void sort(SortKey key, bool ascending);
  // Moves the entry at from to to (both as they are before the move).
  Q_INVOKABLE void move(int from, int to);
  Q_INVOKABLE QUrl source(int index) const;

  // What plays after the current entry (also when it ends) or before it:
  // a random other entry with shuffle on, wrapping around with loop on; -1
  // for nothing.
  int nextIndex() const;
  int previousIndex() const;
  bool contains(const QUrl& source) const;
  // What a link's page says it is (LinkResolver): its title stands for the
  // name, and the length; both kept.
  void describe(const QUrl& source, const QString& title, qint64 duration_ms);
  // A source's file name: the last segment of its path, decoded (content://
  // URIs end in an encoded document id), or the whole URL.
  static QString nameOf(const QUrl& source);

 signals:
  void countChanged();
  void currentIndexChanged();
  void shuffleChanged();
  void loopChanged();
  // The current entry was removed; currentIndex now points to the one that
  // took its place, or is -1 when the list is empty.
  void currentRemoved();

 private:
  struct Entry {
    QUrl source;
    QString name;
    bool movie = true;
    QUrl thumbnail;
    qint64 duration_ms = -1;
    QString title;  // A link's, from its page; it shows instead of name.
  };

  Entry entryFor(const QUrl& source, qint64 duration_ms = -1,
                 const QString& title = QString());
  void thumbnailReady(const QUrl& source, const QString& file,
                      qint64 duration_ms);
  int randomOther() const;
  void save();

  QList<Entry> entries_;
  int current_ = -1;
  bool shuffle_ = false;
  bool loop_ = false;
  QSettings settings_;
  Thumbnailer thumbnailer_;
};

#endif  // PLAYLISTMODEL_H
