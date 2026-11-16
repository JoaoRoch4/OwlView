// SPDX-License-Identifier: BSD-3-Clause

#include "playersession.h"

#include <QByteArray>
#include <QDateTime>
#include <QGuiApplication>
#include <QImageIOHandler>
#include <QImageReader>
#include <QMediaMetaData>
#include <QSet>
#include <QSize>
#include <QVideoFrame>
#include <QVideoSink>
#include <cstdlib>
#include <string>
#include <utility>

#include "filebrowser.h"
#include "foldermedia.h"
#include "imageinfo.h"
#include "mediakind.h"
#include "preferences.h"
#include "reduce/probe.hpp"
#include "reducemanager.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniObject>
#endif

namespace {

constexpr int kSaveIntervalMs = 3000;

// android.content.pm.ActivityInfo.SCREEN_ORIENTATION_*.
constexpr int kPortrait = 1;
constexpr int kSensorLandscape = 6;  // Either way round, as the sensor says.
// android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON.
constexpr int kKeepScreenOn = 0x80;

QString keyOf(const QUrl& url) { return PositionBook::keyOf(url); }

// Turned by 90° or 270°: phones store tall video wide, tagged like this.
bool isTurned(int degrees) { return (degrees / 90) % 2 != 0; }

void disconnectAll(QList<QMetaObject::Connection>& connections) {
  for (const QMetaObject::Connection& connection : std::as_const(connections)) {
    QObject::disconnect(connection);
  }
  connections.clear();
}

}  // namespace

PlayerSession::PlayerSession(QObject* parent) : QObject(parent) {
  // Folders listed for "Add folder" and "Play next": two at once over FUSE
  // at most (the default is one per core, 8 here).
  folder_pool_.setMaxThreadCount(2);
  connect(&resolver_, &LinkResolver::statusChanged, this,
          &PlayerSession::statusChanged);
  connect(&resolver_, &LinkResolver::resolved, this,
          &PlayerSession::streamResolved);
  connect(&resolver_, &LinkResolver::failed, this,
          [this](const QUrl& page, const QString& message) {
            if (keyOf(page) == key_) emit linkFailed(message);
          });
  save_timer_.setInterval(kSaveIntervalMs);
  connect(&save_timer_, &QTimer::timeout, this, &PlayerSession::notePosition);
  // Android may kill the app at any time once it leaves the screen.
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
          [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive) return;
            notePosition();
            positions_.flush();
          });
  if (const Preferences* prefs = Preferences::instance()) {
    connect(prefs, &Preferences::keepScreenOnChanged, this,
            &PlayerSession::updateKeepScreenOn);
  }
  // The notification's controls (and the lock screen's, a headset's).
  connect(&notification_, &MediaNotification::playRequested, this, [this] {
    if (player_) player_->play();
  });
  connect(&notification_, &MediaNotification::pauseRequested, this, [this] {
    if (player_) player_->pause();
  });
  connect(&notification_, &MediaNotification::nextRequested, this,
          &PlayerSession::next);
  connect(&notification_, &MediaNotification::previousRequested, this,
          &PlayerSession::previous);
  connect(&notification_, &MediaNotification::stopRequested, this, [this] {
    // Swiped from the recent apps: the music stops, the place is kept.
    if (player_) player_->pause();
    notification_.hide();
    notified_.clear();
  });
  connect(&notification_, &MediaNotification::seekRequested, this,
          [this](qint64 position_ms) {
            if (player_) player_->setPosition(position_ms);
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
                [this](QMediaPlayer::PlaybackState state) {
                  updateKeepScreenOn();
                  updateNotification();
                  if (state == QMediaPlayer::PlayingState) {
                    save_timer_.start();
                    if (offered_) {
                      offered_ = false;
                      emit resumedPlaying();
                    }
                    return;
                  }
                  save_timer_.stop();
                  notePosition();
                }),
        connect(player_, &QMediaPlayer::errorOccurred, this,
                &PlayerSession::playbackError),
        connect(player_, &QMediaPlayer::metaDataChanged, this,
                &PlayerSession::readMetaData),
        connect(player_, &QMediaPlayer::metaDataChanged, this,
                &PlayerSession::updateNotification),
        connect(player_, &QMediaPlayer::sourceChanged, this,
                &PlayerSession::updateNotification),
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
              const bool playing =
                  player_->playbackState() == QMediaPlayer::PlayingState;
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
                }),
    };
  }
  applyModes();
  emit playerChanged();
}

void PlayerSession::setLibrary(PlaylistLibrary* library) {
  if (library == library_) return;
  disconnectAll(library_connections_);
  library_ = library;
  if (library_) {
    library_connections_ = {
        connect(library_, &PlaylistLibrary::playingChanged, this,
                [this] { follow(library_->playing()); }),
        // In any playlist, or a playlist closed.
        connect(library_, &PlaylistLibrary::entriesRemoved, this,
                &PlayerSession::forgetRemoved),
    };
  }
  follow(library_ ? library_->playing() : nullptr);
  emit libraryChanged();
}

void PlayerSession::follow(PlaylistModel* playlist) {
  if (playlist == playlist_) return;
  if (!playlist && player_) {
    // The playing playlist was closed: nothing plays.
    notePosition();
    player_->stop();
    unload();
  }
  disconnectAll(playlist_connections_);
  playlist_ = playlist;
  if (playlist_) {
    playlist_connections_ = {
        connect(playlist_, &PlaylistModel::currentRemoved, this,
                [this] {
                  if (!player_) return;
                  player_->stop();
                  if (playlist_->currentIndex() >= 0) {
                    playEntry(playlist_->currentIndex(), false);
                  } else {
                    unload();
                  }
                }),
        connect(playlist_, &PlaylistModel::currentIndexChanged, this,
                &PlayerSession::currentLinkChanged),
        connect(playlist_, &PlaylistModel::currentIndexChanged, this,
                &PlayerSession::updateNotification),
        // The name comes later for a link (yt-dlp's title).
        connect(playlist_, &PlaylistModel::dataChanged, this,
                &PlayerSession::currentLinkChanged),
        connect(playlist_, &PlaylistModel::dataChanged, this,
                &PlayerSession::updateNotification),
    };
  }
  applyModes();
  emit playlistChanged();
  emit currentLinkChanged();
}

void PlayerSession::unload() {
  key_.clear();
  loaded_key_.clear();
  resolver_.cancel();
  setImage(QUrl());
  setTall(false);
  if (player_) player_->setSource(QUrl());
}

void PlayerSession::setTall(bool tall) {
  if (tall == tall_) return;
  tall_ = tall;
  emit videoShapeChanged();
}

PlaylistModel* PlayerSession::adoptShown() {
  if (library_ && library_->shownIndex() != library_->playingIndex()) {
    library_->setPlaying(library_->shownIndex());  // follow() through it.
  }
  return playlist_;
}

ReduceManager* PlayerSession::reducer() const { return reducer_; }

void PlayerSession::setReducer(ReduceManager* reducer) {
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

void PlayerSession::play(int index) {
  adoptShown();
  playEntry(index, true);
}

void PlayerSession::playPlaylist(int row) {
  PlaylistModel* playlist = library_ ? library_->at(row) : nullptr;
  if (!playlist) return;
  if (playlist->count() == 0) {
    library_->show(row);
    emit emptyPlaylistChosen(row);
    return;
  }
  library_->show(row);
  library_->setPlaying(row);
  // Where it was left (the entry, and in it the position PositionBook kept),
  // not from the top.
  playEntry(playlist->resumeIndex(), true);
}

void PlayerSession::playEntry(int index, bool chosen) {
  if (!playlist_ || index < 0 || index >= playlist_->count()) return;
  playlist_->setCurrentIndex(index);
  load(playlist_->source(index), true, chosen);
}

void PlayerSession::next() {
  if (playlist_) playEntry(playlist_->nextIndex(), false);
}

void PlayerSession::previous() {
  if (playlist_) playEntry(playlist_->previousIndex(), false);
}

void PlayerSession::open(const QUrl& source) {
  if (PlaylistModel* playlist = adoptShown()) {
    play(playlist->insertAfterCurrent(source));
  }
}

void PlayerSession::playSource(const QUrl& source) {
  const PlaylistLibrary::Place place =
      library_ ? library_->locate(source) : PlaylistLibrary::Place{};
  if (place.playlist < 0) {
    open(source);
    return;
  }
  library_->show(place.playlist);
  library_->setPlaying(place.playlist);  // follow() through it.
  playEntry(place.row, true);
}

bool PlayerSession::openLink(const QString& text) {
  // As the demo's test (^([a-z]+:){1,2}//.+): a scheme and an authority, so a
  // link with a host, or a file:/// path.
  const QUrl url(text.trimmed(), QUrl::StrictMode);
  const bool link =
      url.isValid() && !url.scheme().isEmpty() &&
      (!url.host().isEmpty() || (url.isLocalFile() && !url.path().isEmpty()));
  if (link) open(url);
  return link;
}

void PlayerSession::add(const QList<QUrl>& sources) {
  // To the playlist on show; it plays only when nothing does.
  PlaylistModel* target = library_ ? library_->shown() : playlist_.data();
  if (!target) return;
  const int first = target->append(sources);
  // Nothing on show: a picture or a link being resolved leaves the player
  // stopped, and must stay.
  const bool idle = player_ &&
                    player_->playbackState() == QMediaPlayer::StoppedState &&
                    image_.isEmpty() && resolver_.status().isEmpty();
  if (first >= 0 && (idle || !playlist_)) {
    adoptShown();
    if (idle) playEntry(first, false);
  }
}

void PlayerSession::addFolder(const QUrl& folder) {
  folder_pool_.start([this, folder] {
    const QList<QUrl> sources = mediaInFolder(folder);
    QMetaObject::invokeMethod(
        this,
        [this, folder, sources] {
          // To the playlist on show (add()), named before it may change.
          const PlaylistModel* target =
              library_ ? library_->shown() : playlist_.data();
          const QString playlist = target ? target->title() : QString();
          add(sources);
          emit folderAdded(folder, PlaylistModel::nameOf(folder),
                           static_cast<int>(sources.size()), playlist);
        },
        Qt::QueuedConnection);
  });
}

void PlayerSession::addPath(const QUrl& path) {
  if (FileBrowser::isFolder(path)) {
    addFolder(path);
  } else {
    add({path});
  }
}

void PlayerSession::addNext(const QUrl& path) {
  // After what plays, in the playlist that plays.
  if (!playlist_ && !adoptShown()) return;
  if (!FileBrowser::isFolder(path)) {
    playlist_->insertAfterCurrent(path);
    return;
  }
  folder_pool_.start([this, path] {
    const QList<QUrl> sources = mediaInFolder(path);
    QMetaObject::invokeMethod(
        this,
        [this, sources] {
          if (playlist_) playlist_->insertAfterCurrent(sources);
        },
        Qt::QueuedConnection);
  });
}

void PlayerSession::fileMoved(const QUrl& from, const QUrl& to) {
  const QString old_path = from.toLocalFile();
  const QString new_path = to.toLocalFile();
  const auto moved = [&](const QString& key) {
    return PositionBook::movedKey(key, old_path, new_path);
  };
  positions_.move(from, to);
  // What plays keeps playing (the file stays open); its position is saved
  // under the new name.
  key_ = moved(key_);
  loaded_key_ = moved(loaded_key_);
  if (!image_.isEmpty() && PlaylistModel::isAt(image_, old_path)) {
    setImage(QUrl(moved(keyOf(image_))));
  }
  if (library_) {
    library_->relocateAll(from, to);
  } else if (playlist_) {
    playlist_->relocate(from, to);
  }
}

void PlayerSession::fileRemoved(const QUrl& url) {
  // Its positions go with its entries (forgetRemoved).
  if (library_) {
    library_->removeAll(url);
  } else if (playlist_) {
    playlist_->removeAt(url);
  }
}

void PlayerSession::resume() {
  // "Resume where it was left" off: the app starts with nothing loaded.
  const Preferences* prefs = Preferences::instance();
  if (prefs && !prefs->resume()) return;
  if (playlist_ && playlist_->currentIndex() >= 0) {
    load(playlist_->source(playlist_->currentIndex()), false);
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
  if (playlist_) playlist_->setCurrentIndex(-1);
}

void PlayerSession::reloadIfCurrent(const QUrl& source) {
  if (!player_ || !playlist_ || playlist_->currentIndex() < 0 ||
      !image_.isEmpty()) {
    return;
  }
  const QUrl current = playlist_->source(playlist_->currentIndex());
  if (current != source) return;
  const bool playing = player_->playbackState() == QMediaPlayer::PlayingState;
  // load() notes the position under the entry's key, and the copy starts
  // there; it must not take the entry for the one already on the player.
  loaded_key_.clear();
  load(current, playing);
}

QUrl PlayerSession::currentLink() const {
  if (!playlist_ || playlist_->currentIndex() < 0) return QUrl();
  const QUrl source = playlist_->source(playlist_->currentIndex());
  return LinkResolver::isPage(source) ? source : QUrl();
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
  if (playlist_) {
    playlist_->setLoop(loop_mode_ == LoopAll);
    playlist_->setShuffle(shuffle_);
  }
}

QString PlayerSession::currentLinkName() const {
  if (currentLink().isEmpty()) return QString();
  return playlist_
      ->data(playlist_->index(playlist_->currentIndex()),
             PlaylistModel::kNameRole)
      .toString();
}

void PlayerSession::load(const QUrl& source, bool play, bool chosen) {
  if (!player_) return;
  notePosition();  // The entry being left.
  if (mediaKindOf(PlaylistModel::nameOf(source)) == MediaKind::kImage) {
    showImage(source);
    return;
  }
  setImage(QUrl());
  if (keyOf(source) == loaded_key_) {  // Already loaded: go on from here.
    key_ = loaded_key_;
    seek_to_ = 0;
    if (play) player_->play();
    return;
  }
  resolver_.cancel();
  offered_ = false;
  play_after_seek_ = play;
  auto_full_screen_ = play && chosen;
  heavy_source_.clear();
  setShape(Shape::kUnknown);
  link_ = LinkResolver::isPage(source) ? source : QUrl();
  link_retried_ = false;
  stream_without_challenge_ = false;
  if (resolver_.needsResolving(source)) {
    constexpr qint64 kStreamLifeMs = qint64{60} * 60 * 1000;
    const auto cached = streams_.constFind(keyOf(source));
    if (cached != streams_.cend() &&
        QDateTime::currentMSecsSinceEpoch() - cached->second < kStreamLifeMs) {
      key_ = keyOf(source);
      seek_to_ = positions_.at(key_);
      stream_without_challenge_ = !cached->first.challenge_solved;
      startMedia(cached->first.url);
      return;
    }
    // The player lets go of the last entry while yt-dlp works: its position
    // is not this one's.
    key_.clear();
    loaded_key_.clear();
    player_->stop();
    player_->setSource(QUrl());
    key_ = keyOf(source);
    seek_to_ = positions_.at(key_);
    resolver_.resolve(source);
    return;
  }
  key_ = keyOf(source);
  seek_to_ = positions_.at(key_);
  // A video converted to 1080p plays from its copy (ReduceManager); the
  // original is checked for the decoder once its metadata comes.
  const QUrl copy = reducer_ ? reducer_->copyOf(source) : QUrl();
  // Only for an entry chosen to play: resume() at start loads the last one
  // paused, under the home screen, where a question would come unasked.
  heavy_source_ = play && copy.isEmpty() ? source : QUrl();
  startMedia(copy.isEmpty() ? source : copy);
}

void PlayerSession::startMedia(const QUrl& url) {
  loaded_key_ = key_;
  player_->setSource(url);
  watchFrames();
  if (seek_to_ == 0 && play_after_seek_) player_->play();
}

void PlayerSession::playbackError(QMediaPlayer::Error /*error*/,
                                  const QString& message) {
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
    qInfo("player: %s on %s; resolving it again", qPrintable(message),
          qPrintable(link_.host()));
    streams_.remove(key_);
    loaded_key_.clear();
    player_->stop();
    player_->setSource(QUrl());
    resolver_.resolve(link_);
    return;
  }
  emit playbackFailed(message);
}

void PlayerSession::streamResolved(const LinkResolver::Stream& stream) {
  const QString key = keyOf(stream.page);
  streams_.insert(key, {stream, QDateTime::currentMSecsSinceEpoch()});
  if (playlist_) {
    playlist_->describe(stream.page, stream.title, stream.duration_ms,
                        stream.thumbnail);
  }
  if (key != key_ || !player_) return;  // The user moved on.
  stream_without_challenge_ = !stream.challenge_solved;
  startMedia(stream.url);
}

void PlayerSession::showImage(const QUrl& source) {
  // The player lets go of the last video first: its position is not this
  // picture's.
  resolver_.cancel();
  key_.clear();
  loaded_key_.clear();
  heavy_source_.clear();
  seek_to_ = 0;
  offered_ = false;
  auto_full_screen_ = false;
  player_->stop();
  player_->setSource(QUrl());
  key_ = keyOf(source);
  // Its shape turns the phone in full screen, as a video's does.
  QImageReader reader(source.isLocalFile() ? source.toLocalFile()
                                           : source.toString());
  // Only one that moves goes to AnimatedImage, which decodes at full size: a
  // still WebP or AVIF photo goes to Image, capped at the screen's pixels.
  image_vector_ = isVectorImage(PlaylistModel::nameOf(source));
  image_animated_ = isAnimatedImage(PlaylistModel::nameOf(source)) &&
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

void PlayerSession::forgetRemoved() {
  // Only what no playlist holds any more: the same file may be in another.
  if (library_) {
    positions_.forgetAllBut(library_->allSources());
  } else if (playlist_) {
    QSet<QUrl> sources;
    for (int row = 0; row < playlist_->count(); ++row) {
      sources.insert(playlist_->source(row));
    }
    positions_.forgetAllBut(sources);
  }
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
  offered_ = true;
  if (play_after_seek_) {
    player_->play();
  } else {
    player_->pause();  // Shows the frame there.
  }
}

void PlayerSession::readMetaData() {
  if (!player_ || !player_->hasVideo()) return;
  const QMediaMetaData meta = player_->metaData();
  const QSize size = meta.value(QMediaMetaData::Resolution).toSize();
  if (size.isEmpty()) return;  // The first frame will tell (watchFrames).
  const bool turned = isTurned(meta.value(QMediaMetaData::Orientation).toInt());
  const int width = turned ? size.height() : size.width();
  const int height = turned ? size.width() : size.height();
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
  emit heavyVideoOpened(source, ReduceManager::summary(width, height, fps));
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
        setShape(width > height ? Shape::kWide : Shape::kTall);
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

void PlayerSession::updateNotification() {
  // Nothing on the player (a picture shows, or the X): no notification.
  if (!player_ || player_->source().isEmpty()) {
    notification_.hide();
    notified_.clear();
    return;
  }
  const QMediaMetaData meta = player_->metaData();
  QString title = meta.stringValue(QMediaMetaData::Title);
  const int current = playlist_ ? playlist_->currentIndex() : -1;
  if (title.isEmpty() && current >= 0) title = playlist_->name(current);
  if (title.isEmpty()) title = PlaylistModel::nameOf(player_->source());
  QString artist = meta.stringValue(QMediaMetaData::ContributingArtist);
  if (artist.isEmpty()) {
    artist = meta.stringValue(QMediaMetaData::AlbumArtist);
  }
  if (artist.isEmpty() && playlist_) artist = playlist_->title();
  const bool playing = player_->playbackState() == QMediaPlayer::PlayingState;
  const QString shown = QStringLiteral("%1\n%2\n%3\n%4\n%5")
                            .arg(title, artist)
                            .arg(playing ? 1 : 0)
                            .arg(player_->duration())
                            .arg(player_->playbackRate());
  if (shown == notified_ && notification_.shown()) return;
  notified_ = shown;
  notified_position_ = player_->position();
  notified_clock_.start();
  notification_.show(title, artist, playing, notified_position_,
                     player_->duration(), player_->playbackRate());
}

void PlayerSession::updateKeepScreenOn() {
  // The screen sleeps as usual for audio, when paused or stopped, and when
  // the settings say so.
  const Preferences* prefs = Preferences::instance();
  const bool keep = player_ && player_->hasVideo() &&
                    player_->playbackState() == QMediaPlayer::PlayingState &&
                    (!prefs || prefs->keepScreenOn());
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

#include "moc_playersession.cpp"  // IWYU pragma: keep
