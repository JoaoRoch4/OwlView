// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLAYLISTLIBRARY_H
#define PLAYLISTLIBRARY_H

#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QSet>
#include <QTimer>
#include <QUrl>

#include "playlistdata.h"
#include "playlistmodel.h"
#include "statefile.h"

namespace owl::library::playlist {

/**
 * The playlists (the drawer's tabs): one PlaylistModel each, all saved in
 * playlists.json (StateFile, off the GUI thread a second after a change), and
 * which of them the drawer shows and which the player plays. There is always
 * at least one. Until 2026-10-24 there was a single playlist in
 * playlist.json: the first run reads it as "Playlist 1" and removes it only
 * once playlists.json reads back.
 */
class PlaylistLibrary : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
  Q_PROPERTY(owl::library::playlist::PlaylistModel* shown READ shown NOTIFY
                 shownChanged FINAL)
  Q_PROPERTY(int shownIndex READ shownIndex NOTIFY shownIndexChanged FINAL)
  /** Null once the playlist that played was closed, until another plays. */
  Q_PROPERTY(owl::library::playlist::PlaylistModel* playing READ playing NOTIFY
                 playingChanged FINAL)
  Q_PROPERTY(
      int playingIndex READ playingIndex NOTIFY playingIndexChanged FINAL)

 public:
  enum Role {
    kNameRole = Qt::UserRole + 1,
    kCountRole,
    kDurationRole, /**< The lengths known, summed, in ms. */
    kCoverRole,    /**< The first entry's thumbnail (image://thumb/…). */
    kIsPlayingRole,
  };

  explicit PlaylistLibrary(QObject* parent = nullptr);

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  int count() const { return static_cast<int>(models_.size()); }
  PlaylistModel* shown() const { return at(shown_); }
  int shownIndex() const { return shown_; }
  PlaylistModel* playing() const { return at(playing_); }
  int playingIndex() const { return playing_; }

  /**
   * A new empty playlist at the end, "Playlist n" with the smallest n free;
   * returns its row.
   */
  Q_INVOKABLE int create();
  /**
   * Closes the playlist at row; false for the last one, which stays. Closing
   * the one that plays leaves nothing playing; the drawer shows the one that
   * took its place.
   */
  Q_INVOKABLE bool close(int row);
  /**
   * Names the playlist at row (trimmed); false for a blank name or no such
   * row.
   */
  Q_INVOKABLE bool rename(int row, const QString& name);
  Q_INVOKABLE void show(int row);
  /** -1: nothing plays. */
  Q_INVOKABLE void setPlaying(int row);
  Q_INVOKABLE owl::library::playlist::PlaylistModel* at(int row) const;
  /**
   * Whether the playlist at row holds path (PlaylistModel::holds): for QML,
   * which can't call into what at() returns (qmllint's compiler category).
   */
  Q_INVOKABLE bool holds(int row, const QUrl& path) const;
  /** Every playlist, in order. */
  QList<PlaylistModel*> all() const { return models_; }
  /** What playlists.json holds of them now (the update's seeds). */
  SavedLibrary savedState() const;

  /**
   * Where a playlist holds source: the one that plays first, then the one on
   * show, then the others in order; playlist -1 when none does.
   */
  struct Place {
    int playlist = -1;
    int row = -1;
  };
  Place locate(const QUrl& source) const;
  /**
   * Whether any playlist holds source (saved positions stay while one does).
   */
  bool containsAnywhere(const QUrl& source) const;
  /**
   * Every source of every playlist, gathered once (PositionBook keeps their
   * positions and forgets the rest).
   */
  QSet<QUrl> allSources() const;
  /** PlaylistModel::relocate and removeAt, in every playlist. */
  void relocateAll(const QUrl& from, const QUrl& to);
  void removeAll(const QUrl& url);

 signals:
  void countChanged();
  void shownChanged();
  void shownIndexChanged();
  void playingChanged();
  void playingIndexChanged();
  /**
   * Entries left a playlist, or a playlist was closed: saved positions may
   * belong to nothing now.
   */
  void entriesRemoved();

 private:
  /** Connects model (already a child) and lists it at the end. */
  void adopt(PlaylistModel* model);
  QString freeName() const;
  /**
   * A playlist changed: its tab's roles again, once per event loop pass
   * however many changes came (a folder added is one per file).
   */
  void touched(PlaylistModel* model);
  void flushTouched();

  /** Before state_: its destructor writes a last snapshot of them. */
  QList<PlaylistModel*> models_;
  int shown_ = 0;
  int playing_ = 0;
  QSet<PlaylistModel*> touched_;
  QTimer touch_timer_;
  owl::core::StateFile state_;
};

}  // namespace owl::library::playlist

#endif  // PLAYLISTLIBRARY_H
