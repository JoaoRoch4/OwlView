// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLAYLISTMODEL_H
#define PLAYLISTMODEL_H

#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QUrl>

#include "mediakind.h"
#include "playlistdata.h"

// A playlist: its name, its entries (local files and links) and the current
// one, with each entry's name, thumbnail, shape and duration (ThumbService's
// page table, learnt in the background), and the rules for what plays next
// with shuffle and loop. PlaylistLibrary owns them and saves them all
// (playlists.json): each change here emits changed(). QML only shows it and
// passes the user's taps on.
class PlaylistModel : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
  // "Playlist 1", or the name the user gave it.
  Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged FINAL)
  Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY
                 currentIndexChanged FINAL)
  // PlayerSession's shuffle, handed to the playlist that plays.
  Q_PROPERTY(
      bool shuffle READ shuffle WRITE setShuffle NOTIFY shuffleChanged FINAL)
  // Whether the end of the list wraps to its start (PlayerSession's loop
  // mode sets it).
  Q_PROPERTY(bool loop READ loop WRITE setLoop NOTIFY loopChanged FINAL)
  // The entry at the top of the drawer's list when the user last scrolled
  // it, for the drawer to open there again; -1 for none. Kept by its source,
  // so it follows sorts, moves and removals; saved.
  Q_PROPERTY(
      int viewTop READ viewTop WRITE setViewTop NOTIFY viewTopChanged FINAL)

 public:
  enum Role {
    kSourceRole = Qt::UserRole + 1,
    kNameRole,
    kIsMovieRole,
    kThumbnailRole,  // image://thumb/… (ThumbService), at the size shown.
    kDurationRole,   // In ms; -1 while unknown.
    // The picture's shape, width / height (the thumbnail's, uncropped); 0
    // while unknown. The drawers' frames take it (TileLayout).
    kAspectRole,
    // The file's extension in lower case ("mp4"), for the frame's corner;
    // "mp4" for a link too (README §15).
    kExtRole,
    // ItemKind::Video, Audio, Image (mediaKindOf), or Link for a page.
    kKindRole,
  };

  // Empty; PlaylistLibrary restores the saved ones.
  explicit PlaylistModel(QObject* parent = nullptr);

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  int count() const { return static_cast<int>(entries_.size()); }
  int currentIndex() const { return current_; }
  void setCurrentIndex(int index);
  bool loop() const { return loop_; }
  void setLoop(bool loop);
  bool shuffle() const { return shuffle_; }
  void setShuffle(bool shuffle);
  QString title() const { return title_; }
  void setTitle(const QString& title);
  int viewTop() const { return indexOf(top_); }
  void setViewTop(int index);
  // Where playing the playlist goes on: the current entry, else the one
  // played last (still there), else the first; -1 when empty.
  int resumeIndex() const;
  // The sum of the lengths known, in ms (the playlist tab's "1:23:45").
  qint64 knownDurationMs() const { return known_duration_ms_; }

  // What playlists.json keeps of it, and the way back.
  SavedPlaylist snapshot() const;
  void restore(const SavedPlaylist& saved);

  // Appends sources; returns the first new index, or -1 for none.
  Q_INVOKABLE int append(const QList<QUrl>& sources);
  // Inserts source right after the current entry; returns its index.
  Q_INVOKABLE int insertAfterCurrent(const QUrl& source);
  // Inserts sources right after the current entry, in their order.
  void insertAfterCurrent(const QList<QUrl>& sources);
  Q_INVOKABLE void remove(int index);
  // Empties the list (the playlist panel's bin); the player stops.
  Q_INVOKABLE void clear();
  // Puts the entries in order (the playlist panel's sort menu); the current
  // entry stays current.
  // Not kByName: QML only reaches enum values that start with a capital.
  // ByDate and BySize: a local file's date modified and size; ByType:
  // videos, audio, pictures, then links; ByFolder: the folder's path. What
  // can't be known (a link's size) goes last.
  enum SortKey { ByName, ByDuration, ByDate, BySize, ByType, ByFolder };
  Q_ENUM(SortKey)
  // Named with its class, for QML's compiler (as FileBrowser::sortBy).
  Q_INVOKABLE void sort(PlaylistModel::SortKey key, bool ascending);
  // A random order, once (unlike shuffle, which picks what plays next).
  Q_INVOKABLE void shuffleOrder();
  // The list upside down.
  Q_INVOKABLE void reverse();
  // Moves the entry at from to to (both as they are before the move).
  Q_INVOKABLE void move(int from, int to);
  Q_INVOKABLE QUrl source(int index) const;
  // The entry's name as the list shows it (a link's title, if known).
  Q_INVOKABLE QString name(int index) const;

  // What plays after the current entry (also when it ends) or before it:
  // a random other entry with shuffle on, wrapping around with loop on; -1
  // for nothing.
  int nextIndex() const;
  int previousIndex() const;
  bool contains(const QUrl& source) const;
  // The first entry for source; -1 if none.
  int indexOf(const QUrl& source) const;
  // Points the entries at from (a file, or anything in that folder) at to,
  // as after a rename; returns how many moved.
  int relocate(const QUrl& from, const QUrl& to);
  // Removes the entries at url (a file, or anything in that folder).
  void removeAt(const QUrl& url);
  // What a link's page says it is (LinkResolver): its title stands for the
  // name, and the length; both kept. Its thumbnail, if it has none yet, is
  // downloaded from image.
  void describe(const QUrl& source, const QString& title, qint64 duration_ms,
                const QUrl& image = QUrl());
  // A source's file name: the last segment of its path, decoded (content://
  // URIs end in an encoded document id), or the whole URL.
  static QString nameOf(const QUrl& source);
  // Whether source is the local file at path, or under that folder.
  static bool isAt(const QUrl& source, const QString& path);

 signals:
  void countChanged();
  void currentIndexChanged();
  void shuffleChanged();
  void loopChanged();
  void titleChanged();
  void viewTopChanged();
  // Anything saved changed (entries, their order, names or lengths, the
  // current one, the title): PlaylistLibrary writes playlists.json.
  void changed();
  // The current entry was removed; currentIndex now points to the one that
  // took its place, or is -1 when the list is empty.
  void currentRemoved();

 private:
  struct Entry {
    QUrl source;
    QString name;
    // From the name, once (a MIME lookup each time the list asked made every
    // row's kind and extension cost one).
    MediaKind kind = MediaKind::kNone;
    QString ext;  // "mp4"; empty for a link.
    bool movie = true;
    qint64 duration_ms = -1;
    QString title;  // A link's, from its page; it shows instead of name.
    double aspect = 0;
  };

  Entry entryFor(const QUrl& source, qint64 duration_ms = -1,
                 const QString& title = QString(), double aspect = 0);
  // ThumbService learnt the shapes or lengths of sources.
  void factsChanged(const QList<QUrl>& sources);
  int randomOther() const;
  // Emits changed(), with the known length summed again.
  void save();
  // After a reorder: the current entry found again, the list saved.
  void reordered(const QUrl& current);

  QList<Entry> entries_;
  int current_ = -1;
  QUrl last_;  // The entry played last; stays when current_ goes to -1.
  QUrl top_;   // viewTop's entry.
  bool shuffle_ = false;
  bool loop_ = false;
  QString title_;
  qint64 known_duration_ms_ = 0;
};

#endif  // PLAYLISTMODEL_H
