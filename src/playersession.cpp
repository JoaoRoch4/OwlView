// SPDX-License-Identifier: BSD-3-Clause

#include "playersession.h"

#include <QByteArray>
#include <QCollator>
#include <QDateTime>
#include <QDirListing>
#include <QGuiApplication>
#include <QImageIOHandler>
#include <QImageReader>
#include <QLocale>
#include <QMediaMetaData>
#include <QSettings>
#include <QSize>
#include <QStringList>
#include <QVariantMap>
#include <QVideoFrame>
#include <QVideoSink>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <rfl/json.hpp>
#include <string>
#include <utility>

#include "filebrowser.h"
#include "mediakind.h"
#include "reduce/probe.hpp"
#include "reducemanager.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace {

// Positions in the first 3 s or the last 5 s count as the start.
constexpr qint64 kMinPositionMs = 3000;
constexpr qint64 kEndMarginMs = 5000;
constexpr int kSaveIntervalMs = 3000;

// android.content.pm.ActivityInfo.SCREEN_ORIENTATION_*.
constexpr int kPortrait = 1;
constexpr int kSensorLandscape = 6;  // Either way round, as the sensor says.
// android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON.
constexpr int kKeepScreenOn = 0x80;

QString keyOf(const QUrl& url) { return url.toString(QUrl::FullyEncoded); }

// Turned by 90° or 270°: phones store tall video wide, tagged like this.
bool isTurned(int degrees) { return (degrees / 90) % 2 != 0; }

#ifdef Q_OS_ANDROID
// Adds the videos, audio files and pictures directly in a content:// tree
// (the folder picker's) to found, by name, in one query to its provider; false
// if folder isn't a tree or the query fails. QDirListing would do as well, but
// Qt's content engine asks the provider again for each file's name, type and
// permissions: a folder of 100 videos took over 17 s, with nothing to see.
bool listTree(const QUrl& folder, QList<std::pair<QString, QUrl>>& found) {
  QJniEnvironment env;
  const char* const kContract = "android/provider/DocumentsContract";
  const QJniObject tree = QJniObject::callStaticObjectMethod(
      "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
      QJniObject::fromString(folder.toString(QUrl::FullyEncoded))
          .object<jstring>());
  const bool is_tree =
      tree.isValid() &&
      QJniObject::callStaticMethod<jboolean>(
          kContract, "isTreeUri", "(Landroid/net/Uri;)Z", tree.object());
  if (env.checkAndClearExceptions() || !is_tree) return false;
  // A folder inside the tree (the file browser's) names its document; the
  // picker's tree itself only its root.
  const bool inside =
      folder.path(QUrl::FullyEncoded).contains(QLatin1String("/document/"));
  const QJniObject root_id = QJniObject::callStaticObjectMethod(
      kContract, inside ? "getDocumentId" : "getTreeDocumentId",
      "(Landroid/net/Uri;)Ljava/lang/String;", tree.object());
  const QJniObject children = QJniObject::callStaticObjectMethod(
      kContract, "buildChildDocumentsUriUsingTree",
      "(Landroid/net/Uri;Ljava/lang/String;)Landroid/net/Uri;", tree.object(),
      root_id.object<jstring>());
  if (env.checkAndClearExceptions() || !children.isValid()) return false;

  // DocumentsContract.Document's COLUMN_DOCUMENT_ID, COLUMN_DISPLAY_NAME and
  // COLUMN_MIME_TYPE.
  const QStringList names{QStringLiteral("document_id"),
                          QStringLiteral("_display_name"),
                          QStringLiteral("mime_type")};
  const jobjectArray columns = env->NewObjectArray(
      jsize(names.size()), env.findClass("java/lang/String"), nullptr);
  for (jsize i = 0; i < names.size(); ++i) {
    env->SetObjectArrayElement(
        columns, i, QJniObject::fromString(names.at(i)).object<jstring>());
  }
  const QJniObject resolver =
      QJniObject(QNativeInterface::QAndroidApplication::context().object())
          .callObjectMethod("getContentResolver",
                            "()Landroid/content/ContentResolver;");
  const QJniObject cursor = resolver.callObjectMethod(
      "query",
      "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;"
      "[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;",
      children.object(), columns, jstring(nullptr), jobjectArray(nullptr),
      jstring(nullptr));
  env->DeleteLocalRef(columns);
  if (env.checkAndClearExceptions() || !cursor.isValid()) return false;

  const auto column = [&cursor](jint index) {
    return cursor.callObjectMethod("getString", "(I)Ljava/lang/String;", index)
        .toString();
  };
  while (cursor.callMethod<jboolean>("moveToNext")) {
    const QString name = column(1);
    // Some providers only say application/octet-stream.
    if (mediaKindOfType(column(2)) == MediaKind::kNone &&
        mediaKindOf(name) == MediaKind::kNone) {
      continue;
    }
    const QJniObject document = QJniObject::callStaticObjectMethod(
        kContract, "buildDocumentUriUsingTree",
        "(Landroid/net/Uri;Ljava/lang/String;)Landroid/net/Uri;", tree.object(),
        QJniObject::fromString(column(0)).object<jstring>());
    found.append({name, QUrl(document.toString())});
  }
  cursor.callMethod<void>("close");
  return !env.checkAndClearExceptions();
}
#endif

// The videos, audio files and pictures directly in folder, in natural name
// order ("ep2" before "ep10").
QList<QUrl> mediaIn(const QUrl& folder) {
  QList<std::pair<QString, QUrl>> found;
#ifdef Q_OS_ANDROID
  const bool listed = listTree(folder, found);
#else
  const bool listed = false;
#endif
  if (!listed) {
    found.clear();
    const QString root =
        folder.isLocalFile() ? folder.toLocalFile() : folder.toString();
    for (const QDirListing::DirEntry& entry :
         QDirListing(root, QDirListing::IteratorFlag::FilesOnly)) {
      const QString name = entry.fileName();
      if (mediaKindOf(name) == MediaKind::kNone) continue;
      const QString path = entry.filePath();
      found.append({name, path.startsWith(QLatin1String("content:"))
                              ? QUrl(path)
                              : QUrl::fromLocalFile(path)});
    }
  }
  QCollator collator;
  collator.setNumericMode(true);
  collator.setCaseSensitivity(Qt::CaseInsensitive);
  std::sort(found.begin(), found.end(),
            [&collator](const auto& a, const auto& b) {
              return collator.compare(a.first, b.first) < 0;
            });
  QList<QUrl> sources;
  sources.reserve(found.size());
  for (const auto& item : std::as_const(found)) sources.append(item.second);
  return sources;
}

void disconnectAll(QList<QMetaObject::Connection>& connections) {
  for (const QMetaObject::Connection& connection : std::as_const(connections)) {
    QObject::disconnect(connection);
  }
  connections.clear();
}

}  // namespace

PlayerSession::PlayerSession(QObject* parent)
    : QObject(parent), positions_file_(QStringLiteral("positions.json")) {
  connect(&resolver_, &LinkResolver::statusChanged, this,
          &PlayerSession::statusChanged);
  connect(&resolver_, &LinkResolver::resolved, this,
          &PlayerSession::streamResolved);
  connect(&resolver_, &LinkResolver::failed, this,
          [this](const QUrl& page, const QString& message) {
            if (keyOf(page) == key_) emit linkFailed(message);
          });
  // positions.json (reflect-cpp): ms by source.
  using SavedPositions = std::map<std::string, int64_t>;
  bool migrated = false;
  if (positions_file_.exists()) {
    const auto read =
        rfl::json::read<SavedPositions>(positions_file_.load().toStdString());
    if (read) {
      for (const auto& [source, ms] : *read) {
        positions_.insert(QString::fromStdString(source), ms);
      }
    } else {
      positions_file_.setAside();
    }
  } else {
    // Until 2026-10-18 the positions were in QSettings: moved out of them
    // below, once positions.json is on the disk.
    QSettings settings;
    settings.beginGroup("session");
    const QVariantMap saved = settings.value("positions").toMap();
    for (auto it = saved.cbegin(); it != saved.cend(); ++it) {
      positions_.insert(it.key(), it.value().toLongLong());
    }
    migrated = !saved.isEmpty();
  }
  // A copy on the GUI thread; the JSON is made on the writing thread.
  positions_file_.setSnapshot([this] {
    SavedPositions state;
    for (auto it = positions_.cbegin(); it != positions_.cend(); ++it) {
      state.emplace(it.key().toStdString(), it.value());
    }
    return StateFile::Serializer([state = std::move(state)] {
      return QByteArray::fromStdString(rfl::json::write(state));
    });
  });
  if (migrated) {
    positions_file_.markDirty();
    positions_file_.flushAndWait();  // Once, on the first run of this version.
    QSettings settings;
    settings.beginGroup("session");
    settings.remove("positions");
  }

  save_timer_.setInterval(kSaveIntervalMs);
  connect(&save_timer_, &QTimer::timeout, this, [this] {
    notePosition();
    savePositions();
  });
  // Android may kill the app at any time once it leaves the screen.
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
          [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive) return;
            // Qt's loops keep running in the background (the manifest's
            // background_running, for downloads and conversions): playback
            // stops there as it did when they froze.
            if (state == Qt::ApplicationSuspended && player_ &&
                player_->playbackState() == QMediaPlayer::PlayingState) {
              player_->pause();
            }
            notePosition();
            savePositions();
            positions_file_.flush();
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
                  savePositions();
                }),
        connect(player_, &QMediaPlayer::metaDataChanged, this,
                &PlayerSession::readMetaData),
        connect(player_, &QMediaPlayer::hasVideoChanged, this,
                [this] {
                  readMetaData();
                  updateKeepScreenOn();
                }),
    };
  }
  applyLoopMode();
  emit playerChanged();
}

void PlayerSession::setPlaylist(PlaylistModel* playlist) {
  if (playlist == playlist_) return;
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
                    key_.clear();
                    loaded_key_.clear();
                    resolver_.cancel();
                    setImage(QUrl());
                    player_->setSource(QUrl());
                  }
                }),
        connect(playlist_, &PlaylistModel::rowsRemoved, this,
                &PlayerSession::forgetRemoved),
        connect(playlist_, &PlaylistModel::currentIndexChanged, this,
                &PlayerSession::currentLinkChanged),
        // The name comes later for a link (yt-dlp's title).
        connect(playlist_, &PlaylistModel::dataChanged, this,
                &PlayerSession::currentLinkChanged),
    };
  }
  applyLoopMode();
  emit playlistChanged();
  emit currentLinkChanged();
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

void PlayerSession::play(int index) { playEntry(index, true); }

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
  if (playlist_) play(playlist_->insertAfterCurrent(source));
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
  if (!playlist_) return;
  const int first = playlist_->append(sources);
  // Nothing on show: a picture or a link being resolved leaves the player
  // stopped, and must stay.
  if (first >= 0 && player_ &&
      player_->playbackState() == QMediaPlayer::StoppedState &&
      image_.isEmpty() && resolver_.status().isEmpty()) {
    playEntry(first, false);
  }
}

void PlayerSession::addFolder(const QUrl& folder) {
  folder_pool_.start([this, folder] {
    const QList<QUrl> sources = mediaIn(folder);
    QMetaObject::invokeMethod(
        this, [this, sources] { add(sources); }, Qt::QueuedConnection);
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
  if (!playlist_) return;
  if (!FileBrowser::isFolder(path)) {
    playlist_->insertAfterCurrent(path);
    return;
  }
  folder_pool_.start([this, path] {
    const QList<QUrl> sources = mediaIn(path);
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
    const QUrl url(key);
    if (!PlaylistModel::isAt(url, old_path)) return key;
    return keyOf(
        QUrl::fromLocalFile(new_path + url.toLocalFile().mid(old_path.size())));
  };
  QHash<QString, qint64> positions;
  for (auto it = positions_.cbegin(); it != positions_.cend(); ++it) {
    positions.insert(moved(it.key()), it.value());
  }
  positions_ = positions;
  // What plays keeps playing (the file stays open); its position is saved
  // under the new name.
  key_ = moved(key_);
  loaded_key_ = moved(loaded_key_);
  if (!image_.isEmpty() && PlaylistModel::isAt(image_, old_path)) {
    setImage(QUrl(moved(keyOf(image_))));
  }
  if (playlist_) playlist_->relocate(from, to);
  savePositions();
}

void PlayerSession::fileRemoved(const QUrl& url) {
  // Its positions go with its entries (forgetRemoved).
  if (playlist_) playlist_->removeAt(url);
}

void PlayerSession::resume() {
  if (playlist_ && playlist_->currentIndex() >= 0) {
    load(playlist_->source(playlist_->currentIndex()), false);
  }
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
  applyLoopMode();
  emit loopModeChanged();
}

void PlayerSession::applyLoopMode() {
  if (player_) {
    player_->setLoops(loop_mode_ == LoopOne ? QMediaPlayer::Infinite
                                            : QMediaPlayer::Once);
  }
  if (playlist_) playlist_->setLoop(loop_mode_ == LoopAll);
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
  if (LinkResolver::isPage(source)) {
    constexpr qint64 kStreamLifeMs = 60 * 60 * 1000;
    const auto cached = streams_.constFind(keyOf(source));
    if (cached != streams_.cend() &&
        QDateTime::currentMSecsSinceEpoch() - cached->second < kStreamLifeMs) {
      key_ = keyOf(source);
      seek_to_ = positions_.value(key_, 0);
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
    seek_to_ = positions_.value(key_, 0);
    resolver_.resolve(source);
    return;
  }
  key_ = keyOf(source);
  seek_to_ = positions_.value(key_, 0);
  // A video converted to 1080p plays from its copy (ReduceManager); the
  // original is checked for the decoder once its metadata comes.
  const QUrl copy = reducer_ ? reducer_->copyOf(source) : QUrl();
  heavy_source_ = copy.isEmpty() ? source : QUrl();
  startMedia(copy.isEmpty() ? source : copy);
}

void PlayerSession::startMedia(const QUrl& url) {
  loaded_key_ = key_;
  player_->setSource(url);
  watchFrames();
  if (seek_to_ == 0 && play_after_seek_) player_->play();
}

void PlayerSession::streamResolved(const LinkResolver::Stream& stream) {
  const QString key = keyOf(stream.page);
  streams_.insert(key, {stream, QDateTime::currentMSecsSinceEpoch()});
  if (playlist_) {
    playlist_->describe(stream.page, stream.title, stream.duration_ms,
                        stream.thumbnail);
  }
  if (key != key_ || !player_) return;  // The user moved on.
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
  image_animated_ = isAnimatedImage(PlaylistModel::nameOf(source)) &&
                    reader.supportsAnimation();
  setImage(source);
  QSize size = reader.size();
  if (reader.transformation() & QImageIOHandler::TransformationRotate90) {
    size.transpose();
  }
  setShape(Shape::kUnknown);
  if (!size.isEmpty()) {
    setShape(size.width() > size.height() ? Shape::kWide : Shape::kTall);
  }
}

void PlayerSession::setImage(const QUrl& image) {
  if (image.isEmpty()) image_animated_ = false;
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
  return !image_.isEmpty() && isVectorImage(PlaylistModel::nameOf(image_));
}

void PlayerSession::notePosition() {
  // While a seek is pending, the saved position still stands.
  if (!player_ || key_.isEmpty() || seek_to_ > 0) return;
  const qint64 position = player_->position();
  const qint64 duration = player_->duration();
  if (position > kMinPositionMs &&
      (duration <= 0 || position < duration - kEndMarginMs)) {
    positions_.insert(key_, position);
  } else {
    positions_.remove(key_);
  }
}

void PlayerSession::savePositions() {
  // Written within a second, off the GUI thread (StateFile).
  positions_file_.markDirty();
}

void PlayerSession::forgetRemoved() {
  positions_.removeIf([this](QHash<QString, qint64>::iterator it) {
    return !playlist_ || !playlist_->contains(QUrl(it.key()));
  });
  savePositions();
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
  emit heavyVideoOpened(source, tr("%1 × %2, %3 fps")
                                    .arg(width)
                                    .arg(height)
                                    .arg(QLocale().toString(
                                        std::round(fps * 100) / 100, 'g', 4)));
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
        const bool turned = isTurned(int(frame.surfaceFormat().rotation()) +
                                     int(frame.rotation()));
        const QSize size = frame.size();
        const int width = turned ? size.height() : size.width();
        const int height = turned ? size.width() : size.height();
        setShape(width > height ? Shape::kWide : Shape::kTall);
      });
}

void PlayerSession::setShape(Shape shape) {
  if (shape != Shape::kUnknown) disconnect(frame_connection_);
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
        "setRequestedOrientation", jint(value));
  });
#endif
}

void PlayerSession::updateKeepScreenOn() {
  // The screen sleeps as usual for audio, and when paused or stopped.
  const bool keep = player_ && player_->hasVideo() &&
                    player_->playbackState() == QMediaPlayer::PlayingState;
  if (keep == keep_screen_on_) return;
  keep_screen_on_ = keep;
#ifdef Q_OS_ANDROID
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([keep] {
    const QJniObject window =
        QJniObject(QNativeInterface::QAndroidApplication::context().object())
            .callObjectMethod("getWindow", "()Landroid/view/Window;");
    if (!window.isValid()) return;
    window.callMethod<void>(keep ? "addFlags" : "clearFlags", "(I)V",
                            jint(kKeepScreenOn));
  });
#endif
}
