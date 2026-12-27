// SPDX-License-Identifier: BSD-3-Clause

#include "playersession.h"

#include <owl/external/qt/async/thread.h>

#include <QByteArray>
#include <QDateTime>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHashFunctions>
#include <QImageIOHandler>
#include <QImageReader>
#include <QMediaMetaData>
#include <QPointer>
#include <QSet>
#include <QSize>
#include <QVideoFrame>
#include <QVideoSink>
#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>

#include "applogcalls.h"
#include "emojinames.h"
#include "filebrowser.h"
#include "foldermedia.h"
#include "framepacing.h"
#include "imageinfo.h"
#include "mediaentry.h"
#include "mediakind.h"
#include "preferences.h"
#include "reduce/probe.hpp"
#include "reducemanager.h"
#include "snapshotqueue.h"
#include "thumbservice.h"
#include "ytdlpattempts.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniObject>
#endif

namespace owl::media::playback {

namespace {

constexpr int kSaveIntervalMs = 3000;

/** android.content.pm.ActivityInfo.SCREEN_ORIENTATION_*. */
constexpr int kPortrait = 1;
constexpr int kSensorLandscape =
    6; /**< Either way round, as the sensor says. */
/** android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON. */
constexpr int kKeepScreenOn = 0x80;

QString keyOf(const QUrl& url) {
  return owl::library::home::PositionBook::keyOf(url);
}

/** Turned by 90° or 270°: phones store tall video wide, tagged like this. */
bool isTurned(int degrees) { return (degrees / 90) % 2 != 0; }

void disconnectAll(QList<QMetaObject::Connection>& connections) {
  for (const QMetaObject::Connection& connection : std::as_const(connections)) {
    QObject::disconnect(connection);
  }
  connections.clear();
}

/** What the notification and the lock screen may show of what plays. */
struct Shown {
  QString title;
  QString artist;
  QByteArray art;
};

/**
 * In privacy mode (Preferences::blurThumbs; the user, 2026-12-27: "conserta
 * a censura do título"), the emoji the app shows for the name in place of
 * it, and neither the artist nor the picture, which Android would show
 * sharp; otherwise all of it.
 */
Shown shownOf(const QString& title, const QString& artist,
              const QByteArray& art) {
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  if (prefs == nullptr || !prefs->blurThumbs()) return {title, artist, art};
  return {owl::presentation::ui::emojiName(title), QString(), QByteArray()};
}

}  // namespace

PlayerSession::PlayerSession(QObject* parent) : QObject(parent) {
  connect(&still_, &StillPicture::changed, this, [this] {
    updateKeepScreenOn();
    emit listeningChanged();
  });
  // Folders listed for "Add folder" and "Play next": two at once over FUSE
  // at most (the default is one per core, 8 here).
  folder_pool_.setMaxThreadCount(2);
  connect(&resolver_, &owl::connection::link::LinkResolver::statusChanged, this,
          &PlayerSession::statusChanged);
  connect(&resolver_, &owl::connection::link::LinkResolver::resolved, this,
          &PlayerSession::streamResolved);
  connect(&resolver_, &owl::connection::link::LinkResolver::failed, this,
          [this](const QUrl& page, const QString& message) {
            if (keyOf(page) == key_) emit linkFailed(message);
          });
  connect(&resolver_, &owl::connection::link::LinkResolver::listed, this,
          &PlayerSession::listResolved);
  connect(&ahead_, &owl::connection::link::LinkResolver::statusChanged, this,
          &PlayerSession::statusChanged);
  connect(&ahead_, &owl::connection::link::LinkResolver::resolved, this,
          [this](const owl::connection::link::LinkResolver::Stream& stream) {
            ahead_key_.clear();
            streamResolved(stream);
          });
  connect(&ahead_, &owl::connection::link::LinkResolver::failed, this,
          [this](const QUrl& page, const QString& /*message*/) {
            ahead_failed_ = std::exchange(ahead_key_, QString());
            // It is wanted by now: asked again, and this time it says why.
            if (keyOf(page) == key_) resolver_.resolve(page);
          });
  connect(&stream_, &StreamBuffer::changed, this, [this] {
    emit statusChanged();
    if (playing() != was_playing_) updatePlaying();
  });
  connect(&rest_, &PlayerRest::restNow, this, &PlayerSession::rest);
  connect(&rest_, &PlayerRest::wakeNow, this, [this] { wake(false); });
  // Active or Inactive (the notification shade): still on the screen.
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
          [this](Qt::ApplicationState state) {
            rest_.setForeground(state == Qt::ApplicationActive ||
                                state == Qt::ApplicationInactive);
          });
  save_timer_.setInterval(kSaveIntervalMs);
  connect(&save_timer_, &QTimer::timeout, this, &PlayerSession::notePosition);
  connect(&save_timer_, &QTimer::timeout, this, &PlayerSession::prepareNext);
  // Android may kill the app at any time once it leaves the screen.
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
          [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive) return;
            notePosition();
            positions_.flush();
          });
  if (const owl::core::Preferences* prefs =
          owl::core::Preferences::instance()) {
    connect(prefs, &owl::core::Preferences::keepScreenOnChanged, this,
            &PlayerSession::updateKeepScreenOn);
    // Privacy mode on or off: the notification says it again, at rest too
    // (what it keeps is the real one; shownOf() hides it).
    connect(prefs, &owl::core::Preferences::blurThumbsChanged, this, [this] {
      if (!rest_.rested()) {
        updateNotification();
      } else if (notification_.shown()) {
        const Shown seen = shownOf(notice_.title, notice_.artist, notice_.art);
        notification_.show(seen.title, seen.artist, seen.art, false,
                           notified_position_, notice_.duration_ms,
                           notice_.speed);
      }
    });
  }
  // The video's thumbnail in the notification: one made after it started
  // playing shows once made.
  if (const owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    connect(thumbs, &owl::media::thumbs::ThumbService::pictureMade, this,
            [this](const QUrl& source) {
              if (player_ && source == player_->source()) updateNotification();
            });
    connect(thumbs, &owl::media::thumbs::ThumbService::factsChanged, this,
            [this](const QList<QUrl>& sources) {
              if (player_ && sources.contains(player_->source())) {
                updateNotification();
              }
            });
  }
  // The notification's controls (and the lock screen's, a headset's).
  connect(&notification_,
          &owl::android::notify::MediaNotification::playRequested, this,
          [this] {
            // At rest (let go of in the background): loaded back, to play.
            if (rest_.rested()) {
              wake(true);
            } else if (player_) {
              player_->play();
            }
          });
  connect(&notification_,
          &owl::android::notify::MediaNotification::pauseRequested, this,
          [this] {
            stream_.stopWaiting();
            if (player_) player_->pause();
          });
  connect(&notification_,
          &owl::android::notify::MediaNotification::nextRequested, this,
          &PlayerSession::next);
  connect(&notification_,
          &owl::android::notify::MediaNotification::previousRequested, this,
          &PlayerSession::previous);
  connect(&notification_,
          &owl::android::notify::MediaNotification::stopRequested, this,
          [this] {
            // Swiped from the recent apps: the music stops, the place is kept.
            stream_.stopWaiting();
            if (player_) player_->pause();
            notification_.hide();
            notified_.clear();
          });
  connect(&notification_,
          &owl::android::notify::MediaNotification::seekRequested, this,
          [this](qint64 position_ms) {
            if (rest_.rested()) {
              seekAtRest(position_ms);
            } else if (player_) {
              player_->setPosition(position_ms);
            }
          });
  requestOrientation();
}

PlayerSession::~PlayerSession() {
  folder_pool_.waitForDone();  // A listing in progress posts back to this.
}

void PlayerSession::setPlayer(QMediaPlayer* player) {
  if (player == player_) return;
  disconnectAll(player_connections_);
  player_ = player;
  if (player_) {
    player_connections_ = {
        connect(player_, &QMediaPlayer::mediaStatusChanged, this,
                [this](QMediaPlayer::MediaStatus status) {
                  if (status == QMediaPlayer::LoadedMedia ||
                      status == QMediaPlayer::BufferedMedia) {
                    // Audio alone: no tall picture to lay out around.
                    if (!player_->hasVideo() && image_.isEmpty()) {
                      setTall(false);
                      cover_.clear();  // Audio: no frame will come.
                    }
                    applyResume();
                  } else if (status == QMediaPlayer::EndOfMedia &&
                             player_->loops() != QMediaPlayer::Infinite) {
                    next();
                  }
                }),
        connect(player_, &QMediaPlayer::seekableChanged, this,
                &PlayerSession::applyResume),
        connect(player_, &QMediaPlayer::playbackStateChanged, this,
                &PlayerSession::updatePlaying),
        connect(player_, &QMediaPlayer::errorOccurred, this,
                &PlayerSession::playbackError),
        connect(player_, &QMediaPlayer::metaDataChanged, this,
                &PlayerSession::readMetaData),
        connect(player_, &QMediaPlayer::metaDataChanged, this,
                &PlayerSession::updateNotification),
        connect(player_, &QMediaPlayer::sourceChanged, this,
                &PlayerSession::updateNotification),
        connect(player_, &QMediaPlayer::hasVideoChanged, this,
                &PlayerSession::updateHolding),
        connect(player_, &QMediaPlayer::durationChanged, this,
                &PlayerSession::updateNotification),
        connect(player_, &QMediaPlayer::playbackRateChanged, this,
                &PlayerSession::updateNotification),
        // A seek: the notification's bar jumps too (Android moves it on by
        // itself while it plays).
        connect(
            player_, &QMediaPlayer::positionChanged, this,
            [this](qint64 position) {
              if (!notification_.shown()) return;
              const bool playing = this->playing();
              const qint64 expected =
                  notified_position_ +
                  (playing && notified_clock_.isValid()
                       ? static_cast<qint64>(
                             static_cast<double>(notified_clock_.elapsed()) *
                             player_->playbackRate())
                       : 0);
              constexpr qint64 kJumpMs = 1500;
              if (std::abs(position - expected) > kJumpMs) {
                notified_.clear();
                updateNotification();
              }
            }),
        connect(player_, &QMediaPlayer::hasVideoChanged, this,
                [this] {
                  readMetaData();
                  updateKeepScreenOn();
                  emit listeningChanged();
                }),
    };
  }
  applyModes();
  emit playerChanged();
}

bool PlayerSession::listening() const {
  return player_ && (!player_->hasVideo() || still_.still() ||
                     owl::connection::web::ytdlp::isYoutubeMusic(QUrl(key_)));
}

bool PlayerSession::playing() const {
  return player_ && (player_->playbackState() == QMediaPlayer::PlayingState ||
                     stream_.waiting());
}

void PlayerSession::updatePlaying() {
  const bool playing = this->playing();
  rest_.setPlaying(playing);
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    thumbs->setPlaying(playing);
  }
  updateKeepScreenOn();
  updateNotification();
  const bool was = std::exchange(was_playing_, playing);
  if (!playing) {
    save_timer_.stop();
    notePosition();
    return;
  }
  if (was) return;
  save_timer_.start();
  if (offered_) {
    offered_ = false;
    emit resumedPlaying();
  }
}

void PlayerSession::setLinks(owl::library::MediaList* links) {
  if (links == links_) return;
  links_ = links;
  emit linksChanged();
}

void PlayerSession::setAddTarget(
    owl::library::playlist::PlaylistModel* target) {
  if (target == add_target_) return;
  add_target_ = target;
  emit addTargetChanged();
}

void PlayerSession::follow(owl::library::playlist::PlayQueue* queue) {
  if (queue == queue_) return;
  if (!queue && player_) {
    // The queue went (its playlist deleted): nothing plays.
    notePosition();
    player_->stop();
    unload();
  }
  disconnectAll(queue_connections_);
  // A frozen list made here goes with the next one.
  if (queue_ && queue_->parent() == this) queue_->deleteLater();
  queue_ = queue;
  neighbours_.setQueue(queue_);
  if (queue_) {
    queue_connections_ = {
        connect(queue_, &QObject::destroyed, this, &PlayerSession::queueGone),
        connect(queue_, &owl::library::playlist::PlayQueue::currentRemoved,
                this,
                [this] {
                  if (!player_) return;
                  player_->stop();
                  if (queue_->currentIndex() >= 0) {
                    playEntry(queue_->currentIndex(), false);
                  } else {
                    unload();
                  }
                }),
        connect(queue_, &owl::library::playlist::PlayQueue::currentIndexChanged,
                this, &PlayerSession::currentLinkChanged),
        connect(queue_, &owl::library::playlist::PlayQueue::currentIndexChanged,
                this, &PlayerSession::updateNotification),
        // The name comes later for a link (yt-dlp's title).
        connect(queue_, &owl::library::playlist::PlayQueue::dataChanged, this,
                &PlayerSession::currentLinkChanged),
        connect(queue_, &owl::library::playlist::PlayQueue::dataChanged, this,
                &PlayerSession::updateNotification),
    };
  }
  applyModes();
  emit queueChanged();
  emit currentLinkChanged();
}

void PlayerSession::queueGone() {
  // Its QPointer is null by now: follow(nullptr) would see no change.
  disconnectAll(queue_connections_);
  neighbours_.setQueue(nullptr);
  if (player_) {
    notePosition();
    player_->stop();
    unload();
  }
  emit queueChanged();
  emit currentLinkChanged();
}

void PlayerSession::unload() {
  letGo();
  // At rest the player was empty already, and says nothing of it.
  rest_.woke(false);
  updateNotification();
}

void PlayerSession::letGo(bool keep_stream) {
  setVideoFps(0);
  setVideoAspect(0, 0);
  key_.clear();
  loaded_key_.clear();
  resolver_.cancel();
  setImage(QUrl());
  setTall(false);
  disconnect(cover_connection_);
  cover_.clear();
  still_.forget();
  if (player_) stream_.set(player_, QUrl(), keep_stream);
}

void PlayerSession::setTall(bool tall) {
  if (tall == tall_) return;
  tall_ = tall;
  emit videoShapeChanged();
}

owl::jobs::ReduceManager* PlayerSession::reducer() const { return reducer_; }

void PlayerSession::setReducer(owl::jobs::ReduceManager* reducer) {
  if (reducer == reducer_) return;
  reducer_ = reducer;
  emit reducerChanged();
}

void PlayerSession::setFullScreen(bool full_screen) {
  if (full_screen == full_screen_) return;
  full_screen_ = full_screen;
  // QML goes full screen inside the wideVideoOpened handler, or for the user.
  full_screen_by_app_ = full_screen && full_screen_requested_;
  emit fullScreenChanged();
  requestOrientation();
}

void PlayerSession::playFrom(owl::library::MediaList* list, int row) {
  if (!list || row < 0 || row >= list->count()) return;
  auto* queue = qobject_cast<owl::library::playlist::PlayQueue*>(list);
  // The history moves an entry to the top as it plays, and next must not
  // skip: what isn't a queue plays from a copy of itself as it is now.
  follow(queue ? queue
               : new owl::library::playlist::SnapshotQueue(list->sources(), row,
                                                           this));
  // The analyzer misses that a SnapshotQueue made with this as parent is
  // this's: a QObject child, deleted with it or by follow().
  // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks)
  playEntry(row, true);
}

void PlayerSession::playInOrder(owl::library::MediaList* list, int row,
                                const QList<QUrl>& order) {
  owl::library::playlist::SnapshotQueue* queue =
      owl::library::playlist::SnapshotQueue::inOrder(list, row, order, this);
  if (!queue) {
    playFrom(list, row);
    return;
  }
  follow(queue);
  playEntry(queue->currentIndex(), true);
}

void PlayerSession::playResults(owl::library::MediaList* list, int row,
                                const QList<QUrl>& results) {
  if (!list || row < 0 || row >= list->count()) return;
  const int current = static_cast<int>(results.indexOf(list->source(row)));
  // Not among them (the search changed meanwhile): the list as before.
  if (current < 0) {
    playFrom(list, row);
    return;
  }
  follow(new owl::library::playlist::SnapshotQueue(results, current, this));
  playEntry(current, true);
}

void PlayerSession::playAmong(const QUrl& source, const QList<QUrl>& sources) {
  const int current = static_cast<int>(sources.indexOf(source));
  if (current < 0) {
    playOutside(source, QString());
    return;
  }
  // A frozen copy of the results: a swipe steps to the next result, not to
  // the next file of the folder.
  follow(new owl::library::playlist::SnapshotQueue(sources, current, this));
  playEntry(current, true);
}

void PlayerSession::playOutside(const QUrl& source, const QString& title) {
  if (source.isEmpty()) return;
  if (!title.isEmpty()) titles_.insert(keyOf(source), title);
  if (owl::library::database::sources::isLink(source)) {
    // On through the links watched, the newest first.
    QList<QUrl> sources{source};
    const QString key = keyOf(source);
    if (links_) {
      for (const QUrl& link : links_->sources()) {
        if (keyOf(link) != key) sources.append(link);
      }
    }
    follow(new owl::library::playlist::SnapshotQueue(sources, 0, this));
    // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks): this owns it.
    if (!title.isEmpty()) queue_->describe(source, title, -1, QUrl());
    playEntry(0, true);
    return;
  }
  auto* queue = new owl::library::playlist::SnapshotQueue({source}, 0, this);
  follow(queue);
  playEntry(0, true);
  // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks): this owns it.
  if (!source.isLocalFile()) return;  // A content:// document: alone.
  // The rest of its folder, in name order, once listed.
  const QUrl folder =
      QUrl::fromLocalFile(QFileInfo(source.toLocalFile()).absolutePath());
  const QPointer<owl::library::playlist::SnapshotQueue> waiting = queue;
  owl::external::qt::async::start(
      folder_pool_, "folder list", [this, folder, waiting] {
        const QList<QUrl> sources = owl::storage::mediaInFolder(folder);
        QMetaObject::invokeMethod(
            this,
            [waiting, sources] {
              if (waiting && !sources.isEmpty()) waiting->fill(sources);
            },
            Qt::QueuedConnection);
      });
}

void PlayerSession::resumeQueue(owl::library::playlist::PlayQueue* queue) {
  if (!queue) return;
  if (queue->count() == 0) {
    emit emptyQueueChosen();
    return;
  }
  follow(queue);
  // Where it was left (the entry, and in it the position PositionBook kept),
  // not from the top.
  playEntry(queue->resumeIndex(), true);
}

void PlayerSession::restoreQueue(owl::library::playlist::PlayQueue* queue) {
  follow(queue);
}

void PlayerSession::playEntry(int index, bool chosen) {
  if (!queue_ || index < 0 || index >= queue_->count()) return;
  queue_->setCurrentIndex(index);
  load(queue_->source(index), true, chosen);
}

void PlayerSession::goTo(int row) { playEntry(row, false); }

void PlayerSession::next() {
  // The one warmed up (Neighbours): shuffled, the queue would answer another.
  if (queue_) playEntry(neighbours_.takeNext(), false);
}

void PlayerSession::previous() {
  if (queue_) playEntry(neighbours_.takePrevious(), false);
}

bool PlayerSession::openLink(const QString& text) {
  // As the demo's test (^([a-z]+:){1,2}//.+): a scheme and an authority, so a
  // link with a host, or a file:/// path.
  const QUrl url(text.trimmed(), QUrl::StrictMode);
  const bool link =
      url.isValid() && !url.scheme().isEmpty() &&
      (!url.host().isEmpty() || (url.isLocalFile() && !url.path().isEmpty()));
  if (link) playOutside(url, QString());
  return link;
}

void PlayerSession::add(const QList<QUrl>& sources) {
  // To addTarget; it plays only when nothing does.
  owl::library::playlist::PlaylistModel* target = add_target_;
  if (!target) return;
  const int first = target->append(sources);
  // Nothing on show: a picture or a link being resolved leaves the player
  // stopped, and must stay.
  const bool idle = player_ &&
                    player_->playbackState() == QMediaPlayer::StoppedState &&
                    image_.isEmpty() && resolver_.status().isEmpty();
  if (first >= 0 && idle) {
    follow(target);
    playEntry(first, false);
  }
}

void PlayerSession::addFolder(const QUrl& folder) {
  owl::external::qt::async::start(folder_pool_, "folder list", [this, folder] {
    const QList<QUrl> sources = owl::storage::mediaInFolder(folder);
    QMetaObject::invokeMethod(
        this,
        [this, folder, sources] {
          // To addTarget (add()), named before it may change.
          const QString playlist =
              add_target_ ? add_target_->title() : QString();
          add(sources);
          emit folderAdded(folder,
                           owl::library::database::sources::nameOf(folder),
                           static_cast<int>(sources.size()), playlist);
        },
        Qt::QueuedConnection);
  });
}

void PlayerSession::addPath(const QUrl& path) {
  if (owl::storage::FileBrowser::isFolder(path)) {
    addFolder(path);
  } else {
    add({path});
  }
}

void PlayerSession::addNext(const QUrl& path) {
  // After what plays, in the queue that plays.
  if (!queue_) return;
  if (!owl::storage::FileBrowser::isFolder(path)) {
    queue_->insertNext({path});
    return;
  }
  owl::external::qt::async::start(folder_pool_, "folder list", [this, path] {
    const QList<QUrl> sources = owl::storage::mediaInFolder(path);
    QMetaObject::invokeMethod(
        this,
        [this, sources] {
          if (queue_) queue_->insertNext(sources);
        },
        Qt::QueuedConnection);
  });
}

void PlayerSession::fileMoved(const QUrl& from, const QUrl& to) {
  const QString old_path = from.toLocalFile();
  const QString new_path = to.toLocalFile();
  const auto moved = [&](const QString& key) {
    return owl::library::home::PositionBook::movedKey(key, old_path, new_path);
  };
  positions_.move(from, to);
  // What plays keeps playing (the file stays open); its position is saved
  // under the new name.
  key_ = moved(key_);
  loaded_key_ = moved(loaded_key_);
  if (!image_.isEmpty() &&
      owl::library::database::sources::isAt(image_, old_path)) {
    setImage(QUrl(moved(keyOf(image_))));
  }
  emit sourceMoved(from, to);
}

void PlayerSession::fileRemoved(const QUrl& url) {
  // Its positions go with its entries (MediaLists).
  emit sourceRemoved(url);
}

void PlayerSession::resume() {
  // "Resume where it was left" off: the app starts with nothing loaded.
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  if (prefs && !prefs->resume()) return;
  if (queue_ && queue_->currentIndex() >= 0) {
    load(queue_->source(queue_->currentIndex()), false);
  }
}

void PlayerSession::close() {
  notePosition();
  positions_.flush();
  // The entry let go of before the stop: stopping rewinds, and the stop's own
  // note would put 0 in place of the position just kept.
  key_.clear();
  loaded_key_.clear();
  if (player_) player_->stop();
  unload();
  setShape(Shape::kUnknown);
  if (queue_) queue_->setCurrentIndex(-1);
}

void PlayerSession::reloadIfCurrent(const QUrl& source) {
  if (!player_ || !queue_ || queue_->currentIndex() < 0 || !image_.isEmpty()) {
    return;
  }
  const QUrl current = queue_->source(queue_->currentIndex());
  if (current != source) return;
  const bool playing = player_->playbackState() == QMediaPlayer::PlayingState;
  // load() notes the position under the entry's key, and the copy starts
  // there; it must not take the entry for the one already on the player.
  loaded_key_.clear();
  load(current, playing);
}

QUrl PlayerSession::currentLink() const {
  const QUrl source = currentSource();
  return owl::connection::link::LinkResolver::isPage(source) ? source : QUrl();
}

QUrl PlayerSession::currentSource() const {
  if (!queue_ || queue_->currentIndex() < 0) return QUrl();
  return queue_->source(queue_->currentIndex());
}

void PlayerSession::cycleLoopMode() {
  loop_mode_ = loop_mode_ == LoopOff   ? LoopOne
               : loop_mode_ == LoopOne ? LoopAll
                                       : LoopOff;
  applyModes();
  emit loopModeChanged();
}

void PlayerSession::setShuffle(bool shuffle) {
  if (shuffle == shuffle_) return;
  shuffle_ = shuffle;
  applyModes();
  emit shuffleChanged();
}

void PlayerSession::applyModes() {
  if (player_) {
    player_->setLoops(loop_mode_ == LoopOne ? QMediaPlayer::Infinite
                                            : QMediaPlayer::Once);
  }
  if (queue_) {
    queue_->setLoop(loop_mode_ == LoopAll);
    queue_->setShuffle(shuffle_);
  }
  // What comes next changed with them: picked again.
  neighbours_.setShuffle(shuffle_);
  neighbours_.repick();
}

QString PlayerSession::currentLinkName() const {
  if (currentLink().isEmpty()) return QString();
  return queue_
      ->data(queue_->index(queue_->currentIndex()),
             owl::library::MediaList::kNameRole)
      .toString();
}

void PlayerSession::load(const QUrl& source, bool play, bool chosen) {
  if (!player_) return;
  notePosition();  // The entry being left.
  rest_.woke(play);
  emit played(source, titles_.take(keyOf(source)));
  if (owl::media::formats::mediaKindOf(owl::library::database::sources::nameOf(
          source)) == owl::media::formats::MediaKind::kImage) {
    showImage(source);
    return;
  }
  setImage(QUrl());
  if (keyOf(source) == loaded_key_) {  // Already loaded: go on from here.
    cover_.clear();                    // Its frame is there.
    key_ = loaded_key_;
    seek_to_ = 0;
    // Or from its scrub's place, with the way back to here.
    if (const auto start = scrub_.take(key_, player_->position(),
                                       QDateTime::currentMSecsSinceEpoch())) {
      owl::core::applog::info(owl::core::applog::kMedia,
                              "scrub: {} (loaded) starts at {} ms",
                              key_.right(40), start->at);
      player_->setPosition(start->at);
      offered_ = false;  // Its way back, not the start's.
      if (start->back_to >= 0) emit returnOffered(start->back_to);
    }
    if (play) player_->play();
    return;
  }
  resolver_.cancel();
  coverUntilFrame(source);
  setVideoFps(0);  // The new one's comes with its metadata.
  setVideoAspect(0, 0);
  offered_ = false;
  return_to_ = -1;
  play_after_seek_ = play;
  auto_full_screen_ = play && chosen;
  heavy_source_.clear();
  setShape(Shape::kUnknown);
  link_ = owl::connection::link::LinkResolver::isPage(source) ? source : QUrl();
  link_retried_ = false;
  together_ = false;
  stream_without_challenge_ = false;
  if (resolver_.needsResolving(source)) {
    constexpr qint64 kStreamLifeMs = qint64{60} * 60 * 1000;
    const auto cached = streams_.constFind(keyOf(source));
    if (cached != streams_.cend() &&
        QDateTime::currentMSecsSinceEpoch() - cached->second < kStreamLifeMs) {
      key_ = keyOf(source);
      seek_to_ = startOf(key_);
      stream_without_challenge_ = !cached->first.challenge_solved;
      startMedia(cached->first.url, cached->first.audio);
      return;
    }
    // The player lets go of the last entry while yt-dlp works: its position
    // is not this one's.
    key_.clear();
    loaded_key_.clear();
    player_->stop();
    stream_.set(player_, QUrl());
    key_ = keyOf(source);
    seek_to_ = startOf(key_);
    // On its way already (prepareNext()): it plays as it comes.
    if (ahead_key_ == key_) {
      emit statusChanged();
      return;
    }
    resolver_.resolve(source);
    return;
  }
  key_ = keyOf(source);
  seek_to_ = startOf(key_);
  // A video converted to 1080p plays from its copy (ReduceManager); the
  // original is checked for the decoder once its metadata comes.
  const QUrl copy = reducer_ ? reducer_->copyOf(source) : QUrl();
  // Only for an entry chosen to play: resume() at start loads the last one
  // paused, under the home screen, where a question would come unasked.
  heavy_source_ = play && copy.isEmpty() ? source : QUrl();
  startMedia(copy.isEmpty() ? source : copy);
}

void PlayerSession::startMedia(const QUrl& url, const QUrl& audio) {
  loaded_key_ = key_;
  if (StreamBuffer::takes(url)) {
    stream_.open(player_, url, audio);
  } else {
    stream_.set(player_, url);
  }
  still_.look(url, stream_.fetch());
  emit listeningChanged();  // Of another page.
  watchFrames();
  if (seek_to_ == 0 && play_after_seek_) player_->play();
}

void PlayerSession::playbackError(QMediaPlayer::Error /*error*/,
                                  const QString& message) {
  // The picture and the sound apart didn't do: one file with both, though
  // smaller.
  if (!together_ && !link_.isEmpty() && keyOf(link_) == key_ &&
      !streams_.value(key_).first.audio.isEmpty()) {
    together_ = true;
    owl::core::applog::warning(owl::core::applog::kMedia,
                               "player: {} on two files of {}; asking for one",
                               message, link_.host());
    streams_.remove(key_);
    loaded_key_.clear();
    player_->stop();
    stream_.set(player_, QUrl());
    resolver_.resolve(link_, false);
    return;
  }
  // A link that can't be brought ahead (a list of pieces, a server without
  // Range): the player gets it as it is, and what follows is about that.
  if (stream_.refused()) {
    const QUrl url = player_->source();
    stream_.set(player_, url);
    watchFrames();
    if (seek_to_ == 0 && play_after_seek_) player_->play();
    return;
  }
  // Once per load, a link is tried again the slow way, and what was learnt of
  // its site corrected: one played straight because it was learnt to be a
  // direct file wasn't one, or YouTube refused a stream got without its JS
  // challenge.
  const bool played_straight = !link_.isEmpty() && player_->source() == link_;
  if (!link_retried_ && keyOf(link_) == key_ &&
      (played_straight || stream_without_challenge_)) {
    link_retried_ = true;
    if (played_straight) {
      resolver_.kinds().forget(link_);
    } else {
      resolver_.kinds().learnChallenge(link_);
    }
    owl::core::applog::info(owl::core::applog::kMedia,
                            "player: {} on {}; resolving it again", message,
                            link_.host());
    streams_.remove(key_);
    loaded_key_.clear();
    player_->stop();
    stream_.set(player_, QUrl());
    resolver_.resolve(link_, !together_);
    return;
  }
  emit playbackFailed(message);
}

void PlayerSession::streamResolved(
    const owl::connection::link::LinkResolver::Stream& stream) {
  const QString key = keyOf(stream.page);
  streams_.insert(key, {stream, QDateTime::currentMSecsSinceEpoch()});
  // A song's own picture has the album's in the middle: the album's stays.
  const QUrl picture = covers_.value(key, stream.thumbnail);
  if (queue_) {
    queue_->describe(stream.page, stream.title, stream.duration_ms, picture);
  }
  emit described(stream.page, stream.title, stream.duration_ms, picture);
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    thumbs->setRemoteImage(stream.page, picture);  // The notification's art.
  }
  if (key != key_ || !player_) return;  // The user moved on.
  stream_without_challenge_ = !stream.challenge_solved;
  startMedia(stream.url, stream.audio);
}

void PlayerSession::listResolved(const QUrl& page,
                                 const owl::connection::link::LinkList& list) {
  emit described(
      page, list.title, -1,
      list.cover.isEmpty() ? list.entries.first().thumbnail : list.cover);
  if (keyOf(page) != key_ || !player_) return;  // The user moved on.
  QList<QUrl> sources;
  for (const owl::connection::link::LinkListEntry& entry : list.entries) {
    sources.append(entry.page);
  }
  auto* queue = new owl::library::playlist::SnapshotQueue(sources, 0, this);
  owl::media::thumbs::ThumbService* thumbs =
      owl::media::thumbs::ThumbService::instance();
  for (const owl::connection::link::LinkListEntry& entry : list.entries) {
    const QUrl picture = list.cover.isEmpty() ? entry.thumbnail : list.cover;
    if (!list.cover.isEmpty()) covers_.insert(keyOf(entry.page), list.cover);
    queue->describe(entry.page, entry.title, entry.duration_ms, picture);
    if (thumbs) thumbs->setRemoteImage(entry.page, picture);
    if (!entry.title.isEmpty()) {
      titles_.insert(keyOf(entry.page), entry.title);
    }
  }
  const bool play = play_after_seek_;
  follow(queue);
  queue->setCurrentIndex(0);
  load(sources.first(), play, true);
}

void PlayerSession::prepareNext() {
  if (!playing() || !ahead_key_.isEmpty()) return;
  const QUrl next = neighbours_.nextSource();
  if (next.isEmpty() || !resolver_.needsResolving(next) ||
      owl::connection::link::isListPage(next)) {
    return;
  }
  const QString key = keyOf(next);
  if (key == key_ || streams_.contains(key) || ahead_failed_ == key) return;
  ahead_key_ = key;
  ahead_.resolve(next);
}

void PlayerSession::showImage(const QUrl& source) {
  // The player lets go of the last video first: its position is not this
  // picture's.
  resolver_.cancel();
  disconnect(cover_connection_);
  cover_.clear();
  setVideoFps(0);
  setVideoAspect(0, 0);
  key_.clear();
  loaded_key_.clear();
  heavy_source_.clear();
  seek_to_ = 0;
  offered_ = false;
  auto_full_screen_ = false;
  player_->stop();
  stream_.set(player_, QUrl());
  updateNotification();  // Come from a rest, the player was empty already.
  key_ = keyOf(source);
  // Its shape turns the phone in full screen, as a video's does.
  QImageReader reader(source.isLocalFile() ? source.toLocalFile()
                                           : source.toString());
  // Only one that moves goes to AnimatedImage, which decodes at full size: a
  // still WebP or AVIF photo goes to Image, capped at the screen's pixels.
  image_vector_ = owl::media::formats::isVectorImage(
      owl::library::database::sources::nameOf(source));
  image_animated_ = owl::media::formats::isAnimatedImage(
                        owl::library::database::sources::nameOf(source)) &&
                    reader.supportsAnimation();
  QSize size = reader.size();
  if (reader.transformation() & QImageIOHandler::TransformationRotate90) {
    size.transpose();
  }
  // Known before imageChanged: QML picks the comic view from it.
  image_size_ = size;
  setImage(source);
  setShape(Shape::kUnknown);
  if (!size.isEmpty()) {
    setShape(size.width() > size.height() ? Shape::kWide : Shape::kTall);
  }
}

void PlayerSession::setImage(const QUrl& image) {
  if (image.isEmpty()) {
    image_animated_ = false;
    image_vector_ = false;
  }
  if (image == image_) {
    // The same picture again: its reader may have said otherwise this time.
    if (!image.isEmpty()) emit imageChanged();
    return;
  }
  image_ = image;
  emit imageChanged();
  updateHolding();
}

void PlayerSession::setShown(bool shown) {
  if (shown == shown_) return;
  shown_ = shown;
  rest_.setShown(shown);
  emit shownChanged();
}

void PlayerSession::updateHolding() {
  // A video or a picture: audio alone holds little.
  rest_.setHolding(!image_.isEmpty() || (player_ && player_->hasVideo()));
}

void PlayerSession::rest() {
  if (!player_) return;
  notePosition();
  positions_.flush();
  // As close(): the entry let go of before the stop, whose note would put 0
  // in place of the position just kept. The queue keeps its current entry.
  key_.clear();
  loaded_key_.clear();
  player_->stop();
  letGo(true);
  owl::core::applog::info(owl::core::applog::kMedia,
                          "player: at rest, its media let go of");
  emit rested();
}

void PlayerSession::wake(bool play) {
  if (!queue_ || queue_->currentIndex() < 0) return;
  owl::core::applog::info(owl::core::applog::kMedia,
                          "player: awake, its media loaded back");
  load(queue_->source(queue_->currentIndex()), play);
}

bool PlayerSession::imageAnimated() const {
  return !image_.isEmpty() && image_animated_;
}

bool PlayerSession::imageVector() const {
  return !image_.isEmpty() && image_vector_;
}

bool PlayerSession::imageLong() const {
  // A still one: an animation or an SVG keeps the usual view.
  return !image_.isEmpty() && !imageAnimated() && !imageVector() &&
         isLongImage(image_size_);
}

void PlayerSession::notePosition() {
  // While a seek is pending, the saved position still stands.
  if (!player_ || key_.isEmpty() || seek_to_ > 0) return;
  positions_.note(key_, player_->position(), player_->duration());
}

void PlayerSession::startNextAt(const QUrl& source, qint64 position_ms) {
  if (source.isEmpty() || position_ms < 0) return;
  scrub_.keep(keyOf(source), position_ms, QDateTime::currentMSecsSinceEpoch());
  owl::core::applog::info(owl::core::applog::kMedia, "scrub: kept {} at {} ms",
                          keyOf(source).right(40), position_ms);
}

qint64 PlayerSession::startOf(const QString& key) {
  const qint64 saved = positions_.at(key);
  const QString pending = scrub_.pending();
  const auto start =
      scrub_.take(key, saved, QDateTime::currentMSecsSinceEpoch());
  if (!start) {
    if (!pending.isEmpty()) {
      owl::core::applog::info(owl::core::applog::kMedia,
                              "scrub: {} kept, {} plays from {} ms: ignored",
                              pending.right(40), key.right(40), saved);
    }
    return saved;
  }
  owl::core::applog::info(owl::core::applog::kMedia,
                          "scrub: {} starts at {} ms (saved {})", key.right(40),
                          start->at, saved);
  return_to_ = start->back_to;
  // 0 is "nothing to seek": the start itself is 1 ms in.
  return std::max<qint64>(1, start->at);
}

void PlayerSession::applyResume() {
  // Qt's FFmpeg backend reports a file seekable while it is still loading,
  // and drops seeks until it is loaded: the seek would be lost, and the pause
  // that follows would then save position 0 over the saved one.
  if (!player_ || seek_to_ <= 0 || !player_->isSeekable() ||
      player_->mediaStatus() == QMediaPlayer::LoadingMedia) {
    return;
  }
  player_->setPosition(seek_to_);
  seek_to_ = 0;
  // At a scrub's place: its way back, instead of going back to the start.
  offered_ = return_to_ < 0;
  if (return_to_ >= 0) {
    emit returnOffered(return_to_);
    return_to_ = -1;
  }
  if (play_after_seek_) {
    player_->play();
  } else {
    player_->pause();  // Shows the frame there.
  }
}

bool PlayerSession::cropsToFill(double video_aspect, double screen_aspect,
                                owl::core::Preferences::FullScreenFill fill) {
  // Preferences::FullScreenFill and framepacing::FillMode, the same order.
  return framepacing::cropsToFill(video_aspect, screen_aspect,
                                  static_cast<framepacing::FillMode>(fill));
}

void PlayerSession::setVideoAspect(int width, int height) {
  const double aspect =
      width > 0 && height > 0 ? static_cast<double>(width) / height : 0;
  if (aspect == video_aspect_) return;
  video_aspect_ = aspect;
  emit videoAspectChanged();
}

void PlayerSession::setVideoFps(double fps) {
  if (fps == video_fps_) return;
  video_fps_ = fps;
  emit videoFpsChanged();
}

void PlayerSession::readMetaData() {
  if (!player_ || !player_->hasVideo()) return;
  const QMediaMetaData meta = player_->metaData();
  setVideoFps(meta.value(QMediaMetaData::VideoFrameRate).toDouble());
  const QSize size = meta.value(QMediaMetaData::Resolution).toSize();
  if (size.isEmpty()) return;  // The first frame will tell (watchFrames).
  const bool turned = isTurned(meta.value(QMediaMetaData::Orientation).toInt());
  const int width = turned ? size.height() : size.width();
  const int height = turned ? size.width() : size.height();
  setVideoAspect(width, height);
  setShape(width > height ? Shape::kWide : Shape::kTall);
  // Past the hardware decoder (FFmpeg then decodes it on the CPU): offered
  // for conversion, once per load, unless answered already.
  const double fps = meta.value(QMediaMetaData::VideoFrameRate).toDouble();
  if (heavy_source_.isEmpty() || fps <= 0) return;
  const QUrl source = std::exchange(heavy_source_, QUrl());
  if (vreduce::fits(width, height, fps) || !reducer_ ||
      !reducer_->shouldAsk(source)) {
    return;
  }
  // Asked with the video held (README §12): a resume seek still to come
  // lands paused, and continueAfterPrompt() plays it if it was to play.
  play_after_prompt_ = play_after_seek_ ||
                       player_->playbackState() == QMediaPlayer::PlayingState;
  play_after_seek_ = false;
  player_->pause();
  emit heavyVideoOpened(source,
                        owl::jobs::ReduceManager::summary(width, height, fps));
}

void PlayerSession::continueAfterPrompt() {
  if (!player_ || !std::exchange(play_after_prompt_, false)) return;
  if (seek_to_ > 0) {
    play_after_seek_ = true;  // applyResume() plays once it seeks.
  } else {
    player_->play();
  }
}

void PlayerSession::watchFrames() {
  disconnect(frame_connection_);
  QVideoSink* sink = player_ ? player_->videoSink() : nullptr;
  if (!sink) return;
  frame_connection_ = connect(
      sink, &QVideoSink::videoFrameChanged, this,
      [this](const QVideoFrame& frame) {
        if (!frame.isValid()) return;
        disconnect(frame_connection_);
        if (shape_ != Shape::kUnknown) return;
        // Qt's FFmpeg backend puts the stream's rotation on the frame's
        // format (QFFmpeg::VideoRenderer), not on the frame: they add up.
        const bool turned =
            isTurned(static_cast<int>(frame.surfaceFormat().rotation()) +
                     static_cast<int>(frame.rotation()));
        const QSize size = frame.size();
        const int width = turned ? size.height() : size.width();
        const int height = turned ? size.width() : size.height();
        setVideoAspect(width, height);
        setShape(width > height ? Shape::kWide : Shape::kTall);
      });
}

void PlayerSession::coverUntilFrame(const QUrl& source) {
  disconnect(cover_connection_);
  QVideoSink* sink = player_ ? player_->videoSink() : nullptr;
  // A song has no frame to wait for.
  const bool song = owl::media::formats::mediaKindOf(
                        owl::library::database::sources::nameOf(source)) ==
                    owl::media::formats::MediaKind::kAudio;
  if (!sink || song) {
    cover_.clear();
    return;
  }
  cover_.waitFor(owl::media::thumbs::ThumbService::imageUrl(source));
  cover_connection_ =
      connect(sink, &QVideoSink::videoFrameChanged, this,
              [this](const QVideoFrame& frame) {
                // A frame of the last video still on its way (its renderer
                // queues them) comes while the new one loads: not this one's.
                const QMediaPlayer::MediaStatus status = player_->mediaStatus();
                const bool loading = status == QMediaPlayer::NoMedia ||
                                     status == QMediaPlayer::LoadingMedia;
                if (loading || !frame.isValid()) return;
                disconnect(cover_connection_);
                cover_.frame(true);
              });
}

void PlayerSession::setShape(Shape shape) {
  if (shape != Shape::kUnknown) {
    disconnect(frame_connection_);
    setTall(shape == Shape::kTall);
  }
  if (shape == shape_) return;
  shape_ = shape;
  emit videoShapeChanged();
  if (shape_ != Shape::kUnknown && auto_full_screen_) {
    auto_full_screen_ = false;
    if (shape_ == Shape::kWide) {
      full_screen_requested_ = true;
      emit wideVideoOpened();
      full_screen_requested_ = false;
    }
  }
  if (shape_ == Shape::kTall && full_screen_ && full_screen_by_app_) {
    emit leaveFullScreen();
  }
  requestOrientation();
}

void PlayerSession::requestOrientation() {
  // Between two videos in full screen, keep the phone as it is.
  if (full_screen_ && shape_ == Shape::kUnknown) return;
  const int value =
      full_screen_ && shape_ == Shape::kWide ? kSensorLandscape : kPortrait;
  if (value == orientation_) return;
  orientation_ = value;
#ifdef Q_OS_ANDROID
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([value] {
    QNativeInterface::QAndroidApplication::context().callMethod<void>(
        "setRequestedOrientation", static_cast<jint>(value));
  });
#endif
}

void PlayerSession::seekAtRest(qint64 position_ms) {
  if (!queue_ || queue_->currentIndex() < 0 || !notification_.shown()) return;
  // Where load() starts it, as if it had been paused there.
  positions_.note(keyOf(queue_->source(queue_->currentIndex())), position_ms,
                  notice_.duration_ms);
  notified_position_ = position_ms;
  const Shown seen = shownOf(notice_.title, notice_.artist, notice_.art);
  notification_.show(seen.title, seen.artist, seen.art, false, position_ms,
                     notice_.duration_ms, notice_.speed);
}

void PlayerSession::updateNotification() {
  // The player empty, its entry a tap on play away: the notification keeps
  // what it says, paused.
  if (rest_.rested()) return;
  // Nothing on the player (a picture shows, or the X): no notification.
  if (!player_ || player_->source().isEmpty()) {
    notification_.hide();
    notified_.clear();
    return;
  }
  const QMediaMetaData meta = player_->metaData();
  QString title = meta.stringValue(QMediaMetaData::Title);
  const int current = queue_ ? queue_->currentIndex() : -1;
  if (title.isEmpty() && current >= 0) title = queue_->name(current);
  if (title.isEmpty()) {
    title = owl::library::database::sources::nameOf(player_->source());
  }
  QString artist = meta.stringValue(QMediaMetaData::ContributingArtist);
  if (artist.isEmpty()) {
    artist = meta.stringValue(QMediaMetaData::AlbumArtist);
  }
  if (artist.isEmpty()) artist = streams_.value(key_).first.artist;
  if (artist.isEmpty() && queue_) artist = queue_->title();
  const bool playing = this->playing();
  // Empty until it is made, off this thread: pictureMade brings us back.
  owl::media::thumbs::ThumbService* thumbs =
      owl::media::thumbs::ThumbService::instance();
  // A page's by the page: the player has its stream's passing address.
  const QByteArray art =
      thumbs ? thumbs->pictureBytes(link_.isEmpty() ? player_->source() : link_)
             : QByteArray();
  // What it may show (privacy mode hides it), and the picture by its hash:
  // the bytes only go to Java when it changed. Switching the mode changes
  // it too.
  const Shown seen = shownOf(title, artist, art);
  const QString shown =
      QStringLiteral("%1\n%2\n%3\n%4\n%5\n%6")
          .arg(seen.title, seen.artist, QString::number(qHash(seen.art)))
          .arg(playing ? 1 : 0)
          .arg(player_->duration())
          .arg(player_->playbackRate());
  if (shown == notified_ && notification_.shown()) return;
  notified_ = shown;
  notified_position_ = player_->position();
  notified_clock_.start();
  notice_ = {title, artist, art, player_->duration(), player_->playbackRate()};
  notification_.show(seen.title, seen.artist, seen.art, playing,
                     notified_position_, notice_.duration_ms, notice_.speed);
}

void PlayerSession::updateKeepScreenOn() {
  // The screen sleeps as usual for audio, when paused or stopped, and when
  // the settings say so.
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  const bool keep = player_ && player_->hasVideo() && !still_.still() &&
                    playing() && (!prefs || prefs->keepScreenOn());
  if (keep == keep_screen_on_) return;
  keep_screen_on_ = keep;
#ifdef Q_OS_ANDROID
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([keep] {
    const QJniObject window =
        QJniObject(QNativeInterface::QAndroidApplication::context().object())
            .callObjectMethod("getWindow", "()Landroid/view/Window;");
    if (!window.isValid()) return;
    window.callMethod<void>(keep ? "addFlags" : "clearFlags", "(I)V",
                            static_cast<jint>(kKeepScreenOn));
  });
#endif
}

}  // namespace owl::media::playback

#include "moc_playersession.cpp"  // IWYU pragma: keep
