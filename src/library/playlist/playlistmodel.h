// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLAYLISTMODEL_H
#define PLAYLISTMODEL_H

#include <qqmlregistration.h>

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QUrl>

#include "mediaentry.h"
#include "playlistdata.h"
#include "playqueue.h"

namespace owl::library::playlist {

/**
 * A playlist: its name, its entries (local files and links) and the current
 * one, with each entry's name, thumbnail, shape and duration (ThumbService's
 * page table, learnt in the background), and the rules for what plays next
 * with shuffle and loop. PlaylistLibrary owns them and saves them all
 * (playlists.json): each change here emits changed(). QML only shows it and
 * passes the user's taps on.
 */
class PlaylistModel : public owl::library::playlist::PlayQueue {
  Q_OBJECT
  QML_ELEMENT
  /**
   * The entry at the top of the drawer's list when the user last scrolled
   * it, for the drawer to open there again; -1 for none. Kept by its source,
   * so it follows sorts, moves and removals; saved.
   */
  Q_PROPERTY(
      int viewTop READ viewTop WRITE setViewTop NOTIFY viewTopChanged FINAL)

 public:
  /** Empty; PlaylistLibrary restores the saved ones. */
  explicit PlaylistModel(QObject* parent = nullptr);

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;

  /**
   * MediaList: "Playlist 1", or the name the user gave it; sorted, dragged,
   * emptied and added to from the drawer's header.
   */
  int count() const override { return static_cast<int>(entries_.size()); }
  QString title() const override { return title_; }
  bool reorderable() const override;
  bool clearable() const override;
  bool addable() const override;
  QUrl source(int index) const override;
  QString name(int index) const override;
  int indexOf(const QUrl& source) const override;
  QList<QUrl> sources() const override;
  int relocate(const QUrl& from, const QUrl& to) override;
  void removeAt(const QUrl& url) override;
  void remove(int index) override;
  /** Empties the list (the playlist panel's bin); the player stops. */
  void clear() override;
  void move(int from, int to) override;

  /** PlayQueue. */
  int currentIndex() const override { return current_; }
  void setCurrentIndex(int index) override;
  int nextIndex() const override;
  int previousIndex() const override;
  int resumeIndex() const override;
  /** PlayerSession's shuffle, handed to the playlist that plays. */
  void setShuffle(bool shuffle) override;
  /**
   * Whether the end of the list wraps to its start (PlayerSession's loop
   * mode sets it).
   */
  void setLoop(bool loop) override;
  void insertNext(const QList<QUrl>& sources) override;
  /**
   * Its title and length are kept; its thumbnail, if it has none yet, is
   * downloaded from image.
   */
  void describe(const QUrl& source, const QString& title, qint64 duration_ms,
                const QUrl& image) override;

  bool loop() const { return loop_; }
  bool shuffle() const { return shuffle_; }
  void setTitle(const QString& title);
  int viewTop() const { return indexOf(top_); }
  void setViewTop(int index);
  /** The sum of the lengths known, in ms (the playlist tab's "1:23:45"). */
  qint64 knownDurationMs() const { return known_duration_ms_; }

  /** What playlists.json keeps of it, and the way back. */
  SavedPlaylist snapshot() const;
  void restore(const SavedPlaylist& saved);

  /** Appends sources; returns the first new index, or -1 for none. */
  Q_INVOKABLE int append(const QList<QUrl>& sources);
  /**
   * append() for the ones it doesn't have yet (the files ticked, Selection);
   * how many went in.
   */
  Q_INVOKABLE int appendNew(const QList<QUrl>& sources);
  /**
   * Whether an entry is path (a file or a link) or lies inside it (a
   * folder): the file browser's ✓, for the playlist its + adds to.
   */
  Q_INVOKABLE bool holds(const QUrl& path) const;
  /** Inserts source right after the current entry; returns its index. */
  Q_INVOKABLE int insertAfterCurrent(const QUrl& source);
  /**
   * Puts the entries in order (the playlist panel's sort menu); the current
   * entry stays current.
   * Once, by MediaList::SortKey (entryorder.h). Named with its class, for
   * QML's compiler (as FileBrowser::sortBy).
   */
  Q_INVOKABLE void sort(owl::library::MediaList::SortKey key, bool ascending);
  /** A random order, once (unlike shuffle, which picks what plays next). */
  Q_INVOKABLE void shuffleOrder();
  /** The list upside down. */
  Q_INVOKABLE void reverse();

  bool contains(const QUrl& source) const;

 signals:
  void viewTopChanged();
  /**
   * Anything saved changed (entries, their order, names or lengths, the
   * current one, the title): PlaylistLibrary writes playlists.json.
   */
  void changed();

 private:
  using Entry = owl::library::database::sources::Entry;

  /** ThumbService learnt the shapes or lengths of sources. */
  void factsChanged(const QList<QUrl>& sources);
  int randomOther() const;
  /** Emits changed(), with the known length summed again. */
  void save();
  /** After a reorder: the current entry found again, the list saved. */
  void reordered(const QUrl& current);

  QList<Entry> entries_;
  int current_ = -1;
  QUrl last_; /**< The entry played last; stays when current_ goes to -1. */
  QUrl top_;  /**< viewTop's entry. */
  bool shuffle_ = false;
  bool loop_ = false;
  QString title_;
  qint64 known_duration_ms_ = 0;
};

}  // namespace owl::library::playlist

#endif  // PLAYLISTMODEL_H
