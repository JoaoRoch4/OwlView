// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLAYERSESSION_H
#define PLAYERSESSION_H

#include <qqmlregistration.h>

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QMediaPlayer>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>

#include "linkresolver.h"
#include "medialist.h"
#include "medianotification.h"
#include "neighbours.h"
#include "playerrest.h"
#include "playlistmodel.h"
#include "playqueue.h"
#include "positionbook.h"
#include "preferences.h"
#include "scrubplace.h"
#include "stillpicture.h"
#include "streambuffer.h"
#include "videocover.h"

namespace owl::jobs {
class ReduceManager;
}  // namespace owl::jobs

namespace owl::media::playback {

/**
 * Plays a queue and remembers where each entry was, out of QML:
 * - the queue is the list the user played from (2026-11-15): a playlist
 *   plays itself; the history, the online list, a folder or a link play from
 *   a frozen copy made here (SnapshotQueue). next(), previous(), the end of
 *   an entry and "play next" stay in it. It knows no list by name: Main.qml
 *   hands it what to play and passes played() on to the history (MediaLists);
 * - playFrom(), playOutside(), resumeQueue(), next(), previous() and
 *   resume() pick and load entries; at the end of one, the next plays;
 *   removing the current one plays the entry that took its place;
 * - a video past the hardware decoder is held while heavyVideoOpened's
 *   question is up (continueAfterPrompt());
 * - each entry's position is saved (PositionBook): loading an entry seeks
 * there
 *   once the media is loaded, then plays or stays paused, and
 *   resumedPlaying() marks when to offer going back to the start; a video
 *   scrubbed on its thumbnail just before starts at the scrub's place
 *   instead (startNextAt(), ScrubPlace), and returnOffered() offers the
 *   saved position;
 * - the video's shape comes from its metadata (rotation tag included) or else
 *   from its first frame; a wide video opened to play asks once for full
 *   screen, and in full screen the phone turns to the video's shape;
 * - while a video plays, the screen stays on;
 * - a local video past the hardware decoder offers its conversion to 1080p
 *   (heavyVideoOpened), and one converted plays from its copy (ReduceManager).
 */
class PlayerSession : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_MOC_INCLUDE("reducemanager.h")
  Q_PROPERTY(QMediaPlayer* player READ player WRITE setPlayer NOTIFY
                 playerChanged FINAL)
  /** What plays; null when nothing does. */
  Q_PROPERTY(owl::library::playlist::PlayQueue* queue READ queue NOTIFY
                 queueChanged FINAL)
  /**
   * The links watched (the online list): a link opened goes on through them.
   */
  Q_PROPERTY(owl::library::MediaList* links READ links WRITE setLinks NOTIFY
                 linksChanged FINAL)
  /**
   * Where add(), addFolder() and addPath() put what they get: the playlist
   * on show, else the first one (until "Add to a playlist…" asks).
   */
  Q_PROPERTY(owl::library::playlist::PlaylistModel* addTarget READ addTarget
                 WRITE setAddTarget NOTIFY addTargetChanged FINAL)
  /** Where each source was left (the home screen's Continue watching). */
  Q_PROPERTY(
      owl::library::home::PositionBook* positions READ positions CONSTANT FINAL)
  /**
   * Whether next and previous pick a random entry, in whichever playlist
   * plays (the playback bar's button).
   */
  Q_PROPERTY(
      bool shuffle READ shuffle WRITE setShuffle NOTIFY shuffleChanged FINAL)
  Q_PROPERTY(bool fullScreen READ fullScreen WRITE setFullScreen NOTIFY
                 fullScreenChanged FINAL)
  /**
   * The player is on screen (no Home over it): covered a moment, or the app
   * in the background, a paused video or picture is let go of (PlayerRest).
   */
  Q_PROPERTY(bool shown READ shown WRITE setShown NOTIFY shownChanged FINAL)
  Q_PROPERTY(bool videoWide READ videoWide NOTIFY videoShapeChanged FINAL)
  /**
   * The last video or picture shown was taller than wide; it holds while the
   * next one's shape is still unknown (the bar would jump between two tall
   * videos otherwise), and drops once loaded media shows nothing.
   */
  Q_PROPERTY(bool videoTall READ videoTall NOTIFY videoShapeChanged FINAL)
  /**
   * The current entry when it is a picture, shown instead of played (the
   * player is then empty); empty otherwise.
   */
  Q_PROPERTY(QUrl image READ image NOTIFY imageChanged FINAL)
  /**
   * The entries around the one on show, picked ahead of a swipe, which
   * next() and previous() play: VideoStage's Preloader warms them up.
   */
  Q_PROPERTY(owl::media::playback::Neighbours* neighbours READ neighbours
                 CONSTANT FINAL)
  /** A chosen video's thumbnail over the frame until its first frame. */
  Q_PROPERTY(owl::media::playback::VideoCover* cover READ cover CONSTANT FINAL)
  /**
   * A video from the web, brought ahead while it plays, and whether the play
   * waits for it: a player paused by that alone plays, to whoever asks.
   */
  Q_PROPERTY(
      owl::media::playback::StreamBuffer* stream READ stream CONSTANT FINAL)
  /** Whether that picture moves (an animated GIF, WebP or AVIF). */
  Q_PROPERTY(bool imageAnimated READ imageAnimated NOTIFY imageChanged FINAL)
  /** An SVG: drawn by QtQuick.VectorImage, its animations playing. */
  Q_PROPERTY(bool imageVector READ imageVector NOTIFY imageChanged FINAL)
  /**
   * That picture's size as shown (EXIF rotation applied); empty when unknown.
   */
  Q_PROPERTY(QSize imageSize READ imageSize NOTIFY imageChanged FINAL)
  /**
   * A still picture much taller than wide (isLongImage: a webtoon's strip):
   * Main.qml shows it at the screen's width, in full screen, to scroll down.
   */
  Q_PROPERTY(bool imageLong READ imageLong NOTIFY imageChanged FINAL)
  /**
   * What is under way before playing (a link being resolved by yt-dlp), for
   * the user; empty when nothing is.
   */
  Q_PROPERTY(QString status READ status NOTIFY statusChanged FINAL)
  /**
   * The current entry when it is a page link (YouTube…), for "download what
   * plays", and its name; empty otherwise.
   */
  Q_PROPERTY(QUrl currentLink READ currentLink NOTIFY currentLinkChanged FINAL)
  Q_PROPERTY(QString currentLinkName READ currentLinkName NOTIFY
                 currentLinkChanged FINAL)
  /**
   * The queue's current entry, whatever it is; empty when none (the drawer
   * marks it in the list on show).
   */
  Q_PROPERTY(
      QUrl currentSource READ currentSource NOTIFY currentLinkChanged FINAL)
  /**
   * The loaded video's frame rate, from its file; 0 for none, audio or a
   * picture (the screen's rate, ScreenRate).
   */
  Q_PROPERTY(double videoFps READ videoFps NOTIFY videoFpsChanged FINAL)
  /** The video on the player is a picture that stands still (StillPicture). */
  Q_PROPERTY(bool still READ still NOTIFY listeningChanged FINAL)
  /**
   * What is on the player is heard, not watched: no video, a still one, or a
   * page of YouTube Music. Opening something over it doesn't pause it.
   */
  Q_PROPERTY(bool listening READ listening NOTIFY listeningChanged FINAL)
  /**
   * The video's shape on screen (width / height, turned as it shows); 0
   * while unknown, or for none.
   */
  Q_PROPERTY(
      double videoAspect READ videoAspect NOTIFY videoAspectChanged FINAL)
  /**
   * What repeats: nothing, the current entry (the player loops it) or the
   * whole playlist (it wraps around). The playback bar's loop button and the
   * playlist's header cycle it.
   */
  Q_PROPERTY(LoopMode loopMode READ loopMode NOTIFY loopModeChanged FINAL)
  /**
   * The conversions: what to ask when a heavy video opens, and the copies
   * that play in place of their originals.
   */
  Q_PROPERTY(owl::jobs::ReduceManager* reducer READ reducer WRITE setReducer
                 NOTIFY reducerChanged FINAL)

 public:
  /** Not kLoopOff: QML only reaches enum values that start with a capital. */
  enum LoopMode { LoopOff, LoopOne, LoopAll };
  Q_ENUM(LoopMode)

  explicit PlayerSession(QObject* parent = nullptr);
  ~PlayerSession() override;

  QMediaPlayer* player() const { return player_; }
  void setPlayer(QMediaPlayer* player);
  owl::library::playlist::PlayQueue* queue() const { return queue_; }
  owl::library::MediaList* links() const { return links_; }
  void setLinks(owl::library::MediaList* links);
  owl::library::playlist::PlaylistModel* addTarget() const {
    return add_target_;
  }
  void setAddTarget(owl::library::playlist::PlaylistModel* target);
  bool shuffle() const { return shuffle_; }
  void setShuffle(bool shuffle);
  bool fullScreen() const { return full_screen_; }
  void setFullScreen(bool full_screen);
  bool shown() const { return shown_; }
  void setShown(bool shown);
  bool videoWide() const { return shape_ == Shape::kWide; }
  bool videoTall() const { return tall_; }
  QUrl image() const { return image_; }
  Neighbours* neighbours() { return &neighbours_; }
  VideoCover* cover() { return &cover_; }
  StreamBuffer* stream() { return &stream_; }
  bool imageAnimated() const;
  bool imageVector() const;
  QSize imageSize() const { return image_.isEmpty() ? QSize() : image_size_; }
  bool imageLong() const;
  QString status() const {
    // ahead_'s only once it is the wanted entry's.
    if (!ahead_key_.isEmpty() && ahead_key_ == key_) return ahead_.status();
    return resolver_.status().isEmpty() ? stream_.status() : resolver_.status();
  }
  owl::jobs::ReduceManager* reducer() const;
  void setReducer(owl::jobs::ReduceManager* reducer);

  /**
   * Plays the entry at row of list, from its saved position, and goes on in
   * it: a playlist plays itself, any other list a copy of it as it is now.
   */
  Q_INVOKABLE void playFrom(owl::library::MediaList* list, int row);
  /**
   * The same, going on in order (the drawer's sources as shown: a fixed
   * list's order picked in its sort menu) instead of the list's; a playlist
   * plays itself as playFrom().
   */
  Q_INVOKABLE void playInOrder(owl::library::MediaList* list, int row,
                               const QList<QUrl>& order);
  /**
   * Plays the entry at row of list, going on through results only (a
   * search's, as shown), a playlist's too: a copy of the results, so next
   * and previous (a swipe) step through them (the user, 2026-12-18: "o
   * próximo item tem que ser o próximo resultado da pesquisa e não a
   * playlist").
   */
  Q_INVOKABLE void playResults(owl::library::MediaList* list, int row,
                               const QList<QUrl>& results);
  /**
   * Plays source, going on through sources only (the home screen's or the
   * file browser's search results); source not among them plays as
   * playOutside would.
   */
  Q_INVOKABLE void playAmong(const QUrl& source, const QList<QUrl>& sources);
  /**
   * Plays source with nothing of a list around it (a file from the browser
   * or the home screen, a link opened or shared): a link goes on through the
   * online list (links), a local file through its folder's media in name
   * order (listed in the background), anything else alone. title: a link's,
   * when its sender gave one (the Image Board Helper).
   */
  Q_INVOKABLE void playOutside(const QUrl& source, const QString& title);
  /**
   * Plays queue where it was left (its current entry, else the one played
   * last, else the first; the home screen's playlists); an empty one only
   * says so (emptyQueueChosen).
   */
  Q_INVOKABLE void resumeQueue(owl::library::playlist::PlayQueue* queue);
  /**
   * queue plays from now on, nothing loaded yet (app start: resume() loads
   * its current entry).
   */
  Q_INVOKABLE void restoreQueue(owl::library::playlist::PlayQueue* queue);
  /** The queue's entry at row: where the strip stopped (StageStrip). */
  Q_INVOKABLE void goTo(int row);
  Q_INVOKABLE void next();
  Q_INVOKABLE void previous();
  /**
   * Opens a link typed or pasted in (http, https, rtsp…, or a file:/// path)
   * as playOutside() does; false, and nothing opens, when text isn't one.
   */
  Q_INVOKABLE bool openLink(const QString& text);
  /**
   * Appends sources to addTarget; plays the first of them when nothing is on
   * show (no video playing or paused, no picture, no link being resolved).
   */
  Q_INVOKABLE void add(const QList<QUrl>& sources);
  /**
   * Appends the videos, audio files and pictures in folder (a local path, or
   * a content:// tree from Android's folder picker), in natural name order;
   * listed in the background.
   */
  Q_INVOKABLE void addFolder(const QUrl& folder);
  /** Appends a file, or a folder's contents (addFolder). */
  Q_INVOKABLE void addPath(const QUrl& path);
  /**
   * Right after the current entry, without playing it: a file, or a folder's
   * media in order ("play next").
   */
  Q_INVOKABLE void addNext(const QUrl& path);
  /**
   * A file or folder was renamed (FileActions): the saved positions and what
   * plays follow it to its new place; sourceMoved() tells the lists.
   */
  void fileMoved(const QUrl& from, const QUrl& to);
  /** A file or folder is gone: sourceRemoved() tells the lists. */
  void fileRemoved(const QUrl& url);
  /** Loads the current entry paused at its saved position (app start). */
  Q_INVOKABLE void resume();
  /**
   * A thumbnail's rub left source at position_ms (ScenePreview::placeKept):
   * played soon, it starts there (ScrubPlace).
   */
  Q_INVOKABLE void startNextAt(const QUrl& source, qint64 position_ms);
  /**
   * The player's X (README §1): the position noted and written now, the
   * player stopped and emptied, and no current entry (the playlist keeps
   * them all); the next start resumes nothing.
   */
  Q_INVOKABLE void close();
  /**
   * The question heavyVideoOpened brought is answered (or dismissed): the
   * video plays on if it was to play.
   */
  Q_INVOKABLE void continueAfterPrompt();
  /**
   * A copy of source is ready (ReduceManager): if source is the current
   * entry, it is loaded again, from the copy, at the same position, playing
   * if it was.
   */
  void reloadIfCurrent(const QUrl& source);
  /** The sources left in the middle, newest first (the home screen). */
  QList<owl::library::home::Resumable> resumable(int limit) const {
    return positions_.resumable(limit);
  }
  owl::library::home::PositionBook* positions() { return &positions_; }

  QUrl currentLink() const;
  QString currentLinkName() const;
  QUrl currentSource() const;
  double videoFps() const { return video_fps_; }
  bool still() const { return still_.still(); }
  bool listening() const;
  double videoAspect() const { return video_aspect_; }
  /**
   * Whether a video of video_aspect fills a screen of screen_aspect in full
   * screen, cropping a sliver (framepacing::cropsToFill): Main.qml's fill
   * mode, the user's request of 2026-11-16 for 2560x1080.
   */
  Q_INVOKABLE static bool cropsToFill(
      double video_aspect, double screen_aspect,
      owl::core::Preferences::FullScreenFill fill);

  LoopMode loopMode() const { return loop_mode_; }
  /** Off, then the current entry, then the whole playlist, then off again. */
  Q_INVOKABLE void cycleLoopMode();

 signals:
  void playerChanged();
  void queueChanged();
  void linksChanged();
  void addTargetChanged();
  void shuffleChanged();
  void fullScreenChanged();
  void shownChanged();
  /**
   * The media was let go of (PlayerRest): the window's memory can go back
   * now (MemoryCare).
   */
  void rested();
  void videoShapeChanged();
  void imageChanged();
  void statusChanged();
  void currentLinkChanged();
  void videoFpsChanged();
  void listeningChanged();
  void videoAspectChanged();
  void loopModeChanged();
  void reducerChanged();
  /**
   * A local video too heavy for the hardware decoder opened (summary: "3840 ×
   * 2160, 60 fps"), and the user hasn't answered for it yet: Main.qml offers
   * its conversion (ReduceManager). Once per load.
   */
  void heavyVideoOpened(const QUrl& source, const QString& summary);
  /** A link couldn't be opened; message says why (yt-dlp's words). */
  void linkFailed(const QString& message);
  /**
   * The player couldn't open what it was given, and nothing is left to try
   * (a link is resolved again first, once: playbackError()).
   */
  void playbackFailed(const QString& message);
  /**
   * A video the user chose to play (play(), open()) is wide; once per load.
   * Not for next, previous or the end of a video: moving on keeps the screen
   * as it is.
   */
  void wideVideoOpened();
  /**
   * A tall video or picture came while in the full screen the app chose
   * (wideVideoOpened): it ends. One the user chose stays.
   */
  void leaveFullScreen();
  /** Playing started from a saved position. */
  void resumedPlaying();
  /**
   * A video started at its scrub's place: the way back to position_ms, the
   * position it had saved (Main.qml's button with the play backwards).
   */
  void returnOffered(qint64 position_ms);
  /**
   * addFolder() is over: count files of folder (named folderName) went into
   * the playlist named playlist (the file browser's ✓ and toast).
   */
  void folderAdded(const QUrl& folder, const QString& folderName, int count,
                   const QString& playlist);
  /** resumeQueue() on an empty playlist: the drawer shows it to fill it. */
  void emptyQueueChosen();
  /**
   * source was loaded to play or show (title: a link's, when its sender gave
   * one): the history and the online list take it (MediaLists::record).
   */
  void played(const QUrl& source, const QString& title);
  /** What a link's page says it is (yt-dlp): its title, length and picture. */
  void described(const QUrl& source, const QString& title, qint64 duration_ms,
                 const QUrl& image);
  /** A file or folder was renamed, or is gone: every list follows. */
  void sourceMoved(const QUrl& from, const QUrl& to);
  void sourceRemoved(const QUrl& url);

 private:
  enum class Shape { kUnknown, kWide, kTall };

  /** chosen: the user picked this entry, so a wide video goes full screen. */
  void playEntry(int index, bool chosen);
  /** queue plays from now on; one made here goes once another replaces it. */
  void follow(owl::library::playlist::PlayQueue* queue);
  /** The queue that played was deleted (a playlist deleted): nothing plays. */
  void queueGone();
  /** Lets go of what was loaded: nothing on show, its notification gone. */
  void unload();
  /** unload()'s first half, and all of rest()'s: the notification stays. */
  void letGo(bool keep_stream = false);
  /** Plays, or waits for more of a video from the web to go on playing. */
  bool playing() const;
  /** playing() may have changed: all that follows it. */
  void updatePlaying();
  /**
   * PlayerRest::restNow: the place noted, the player emptied, the
   * notification left as it is, to play it again.
   */
  void rest();
  /** PlayerRest::wakeNow, or a play at rest: the entry loaded back. */
  void wake(bool play);
  /** Tells PlayerRest whether a video or a picture is loaded. */
  void updateHolding();
  void load(const QUrl& source, bool play, bool chosen = false);
  void showImage(const QUrl& source);
  /**
   * Opens url (the media itself, or a page's stream) for the entry key_.
   * audio: its sound, when that is a file apart.
   */
  void startMedia(const QUrl& url, const QUrl& audio = QUrl());
  /**
   * A list's page (a playlist, an album): its entries are the queue now, and
   * the first plays, if the page was to.
   */
  void listResolved(const QUrl& page,
                    const owl::connection::link::LinkList& list);
  /**
   * The next entry's page resolved while this one plays: a song of a list
   * follows the last in a moment, not after yt-dlp's seconds.
   */
  void prepareNext();
  void streamResolved(
      const owl::connection::link::LinkResolver::Stream& stream);
  void playbackError(QMediaPlayer::Error error, const QString& message);
  void setImage(const QUrl& image);
  void setVideoFps(double fps);
  void setVideoAspect(int width, int height);
  void notePosition();
  void applyResume();
  /**
   * Where key starts: its saved position, or its scrub's place (then
   * return_to_ is set for returnOffered).
   */
  qint64 startOf(const QString& key);
  void readMetaData();
  void watchFrames();
  /**
   * source's thumbnail over the frame (cover_) until the player shows a
   * frame of it: from the choice on, through a link's resolution.
   */
  void coverUntilFrame(const QUrl& source);
  void setShape(Shape shape);
  void setTall(bool tall);
  void requestOrientation();
  void updateKeepScreenOn();
  /**
   * The notification (and the service that keeps playback going in the
   * background) from what the player holds: hidden when it holds nothing,
   * and left as it was, paused, while it rests (the user, 2026-12-23: "faz o
   * app segurar a notificação").
   */
  void updateNotification();
  /** A seek on the notification's bar while at rest: the place it plays from.
   */
  void seekAtRest(qint64 position_ms);
  /**
   * Hands loop_mode_ to the player (LoopOne) and the playlist (LoopAll), and
   * shuffle_ to the playlist.
   */
  void applyModes();

  QPointer<QMediaPlayer> player_;
  QPointer<owl::library::playlist::PlayQueue> queue_;
  QPointer<owl::library::MediaList> links_;
  QPointer<owl::library::playlist::PlaylistModel> add_target_;
  QPointer<owl::jobs::ReduceManager> reducer_;
  QList<QMetaObject::Connection> player_connections_;
  QList<QMetaObject::Connection> queue_connections_;
  QMetaObject::Connection frame_connection_;
  QMetaObject::Connection cover_connection_;
  Neighbours neighbours_{this};
  VideoCover cover_{this};
  StreamBuffer stream_{this};
  StillPicture still_{this}; /**< After stream_, whose fetch it reads. */
  bool was_playing_ = false; /**< As updatePlaying() left it. */
  QTimer save_timer_;
  QThreadPool folder_pool_; /**< Lists folders, off the UI thread. */
  owl::library::home::PositionBook positions_;
  /** When the media is let go of, and when it is loaded back. */
  PlayerRest rest_;
  bool shown_ = true;
  QString key_;        /**< The loaded source, as in positions_. */
  QString loaded_key_; /**< The entry on the player (a page's is its stream). */
  owl::connection::link::LinkResolver resolver_;
  /** For the next entry's page, while this one plays (prepareNext()). */
  owl::connection::link::LinkResolver ahead_{resolver_.kinds()};
  QString ahead_key_;    /**< What ahead_ is at; empty at rest. */
  QString ahead_failed_; /**< What it couldn't: not asked again ahead. */
  /** The web link loaded (a page, or one played straight); empty for a file. */
  QUrl link_;
  bool link_retried_ = false; /**< Resolved again after the player failed. */
  /** link_'s picture and sound came as two files, asked as one after that. */
  bool together_ = false;
  /** link_'s stream was got without YouTube's JS challenge. */
  bool stream_without_challenge_ = false;
  /** An album's cover, by the key of each of its songs (listResolved()). */
  QHash<QString, QUrl> covers_;
  /** The titles playOutside() was given, by key, for played(). */
  QHash<QString, QString> titles_;
  /**
   * A page's stream, by key, with when it was resolved: reused for an hour
   * (they expire), only for this run.
   */
  QHash<QString, std::pair<owl::connection::link::LinkResolver::Stream, qint64>>
      streams_;
  QUrl image_;
  /**
   * The original loaded, until its size and frame rate say whether it is too
   * heavy (readMetaData); empty when checked, or for a link or a copy.
   */
  QUrl heavy_source_;
  bool image_animated_ =
      false; /**< image_ moves (showImage asks its reader). */
  /**
   * image_ is an SVG: worked out once in showImage, not by a MIME lookup at
   * each read of imageVector and imageLong.
   */
  bool image_vector_ = false;
  QSize image_size_;   /**< image_'s, as shown (showImage). */
  qint64 seek_to_ = 0; /**< Where to seek once loaded; 0: done. */
  owl::media::thumbs::ScrubPlace scrub_;
  qint64 return_to_ = -1; /**< returnOffered's, once seek_to_ is applied. */
  double video_fps_ = 0;
  double video_aspect_ = 0;
  bool play_after_seek_ = false;
  /** The heavy video's question is up and the video was to play. */
  bool play_after_prompt_ = false;
  bool tall_ = false;    /**< videoTall(). */
  bool offered_ = false; /**< At a saved position, not played since. */
  bool auto_full_screen_ = false;
  bool full_screen_ = false;
  bool full_screen_requested_ = false; /**< While wideVideoOpened is handled. */
  bool full_screen_by_app_ = false;    /**< Not by the user. */
  Shape shape_ = Shape::kUnknown;
  int orientation_ = -2; /**< The last one requested from Android; -2: none. */
  bool keep_screen_on_ = false;
  owl::android::notify::MediaNotification notification_;
  /**
   * What the notification shows, to tell it only what changed; the position
   * Android projects from notified_position_ and the clock.
   */
  QString notified_;
  /** What it was last told, to tell it again at rest, the player empty. */
  struct Notice {
    QString title;
    QString artist;
    QByteArray art;
    qint64 duration_ms = 0;
    double speed = 1;
  };
  Notice notice_;
  qint64 notified_position_ = 0;
  QElapsedTimer notified_clock_;
  LoopMode loop_mode_ = LoopOff;
  bool shuffle_ = false;
};

}  // namespace owl::media::playback

#endif  // PLAYERSESSION_H
