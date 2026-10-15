// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLAYERSESSION_H
#define PLAYERSESSION_H

#include <qqmlregistration.h>

#include <QHash>
#include <QList>
#include <QMediaPlayer>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QSettings>
#include <QString>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>

#include "playlistmodel.h"

// Plays the playlist and remembers where each entry was, out of QML:
// - play(), next(), previous(), open(), add(), addFolder() and resume() pick
//   and load entries; at the end of one, the next plays; removing the current
//   one plays the entry that took its place;
// - each entry's position is saved (QSettings): loading an entry seeks there
//   once the media is loaded, then plays or stays paused, and
//   resumedPlaying() marks when to offer going back to the start;
// - the video's shape comes from its metadata (rotation tag included) or else
//   from its first frame; a wide video opened to play asks once for full
//   screen, and in full screen the phone turns to the video's shape;
// - while a video plays, the screen stays on.
class PlayerSession : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(
      QMediaPlayer* player READ player WRITE setPlayer NOTIFY playerChanged)
  Q_PROPERTY(PlaylistModel* playlist READ playlist WRITE setPlaylist NOTIFY
                 playlistChanged)
  Q_PROPERTY(bool fullScreen READ fullScreen WRITE setFullScreen NOTIFY
                 fullScreenChanged)
  Q_PROPERTY(bool videoWide READ videoWide NOTIFY videoShapeChanged)

 public:
  explicit PlayerSession(QObject* parent = nullptr);
  ~PlayerSession() override;

  QMediaPlayer* player() const { return player_; }
  void setPlayer(QMediaPlayer* player);
  PlaylistModel* playlist() const { return playlist_; }
  void setPlaylist(PlaylistModel* playlist);
  bool fullScreen() const { return full_screen_; }
  void setFullScreen(bool full_screen);
  bool videoWide() const { return shape_ == Shape::kWide; }

  // Plays the entry at index, from its saved position.
  Q_INVOKABLE void play(int index);
  Q_INVOKABLE void next();
  Q_INVOKABLE void previous();
  // Adds source after the current entry and plays it.
  Q_INVOKABLE void open(const QUrl& source);
  // Appends sources; plays the first of them when nothing is playing.
  Q_INVOKABLE void add(const QList<QUrl>& sources);
  // Appends the videos and audio files in folder (a content:// tree from the
  // folder picker, or a local path), in natural name order; listed in the
  // background.
  Q_INVOKABLE void addFolder(const QUrl& folder);
  // Loads the current entry paused at its saved position (app start).
  Q_INVOKABLE void resume();

 signals:
  void playerChanged();
  void playlistChanged();
  void fullScreenChanged();
  void videoShapeChanged();
  // A video opened to play is wide; once per load.
  void wideVideoOpened();
  // Playing started from a saved position.
  void resumedPlaying();

 private:
  enum class Shape { kUnknown, kWide, kTall };

  void load(const QUrl& source, bool play);
  void notePosition();
  void savePositions();
  void forgetRemoved();
  void applyResume();
  void readMetaData();
  void watchFrames();
  void setShape(Shape shape);
  void requestOrientation();
  void updateKeepScreenOn();

  QPointer<QMediaPlayer> player_;
  QPointer<PlaylistModel> playlist_;
  QList<QMetaObject::Connection> player_connections_;
  QList<QMetaObject::Connection> playlist_connections_;
  QMetaObject::Connection frame_connection_;
  QSettings settings_;
  QTimer save_timer_;
  QThreadPool folder_pool_;           // Lists folders, off the UI thread.
  QHash<QString, qint64> positions_;  // Saved positions (ms), by source.
  QString key_;                       // The loaded source, as in positions_.
  qint64 seek_to_ = 0;                // Where to seek once loaded; 0: done.
  bool play_after_seek_ = false;
  bool offered_ = false;  // At a saved position, not played since.
  bool auto_full_screen_ = false;
  bool full_screen_ = false;
  Shape shape_ = Shape::kUnknown;
  int orientation_ = -2;  // The last one requested from Android; -2: none.
  bool keep_screen_on_ = false;
};

#endif  // PLAYERSESSION_H
