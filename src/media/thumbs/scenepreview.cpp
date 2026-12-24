// SPDX-License-Identifier: BSD-3-Clause

#include "scenepreview.h"

#include <owl/external/qt/async/thread.h>

#include <QChar>
#include <QDateTime>
#include <QFileInfo>
#include <QMetaObject>
#include <utility>

#include "framegrabber.h"
#include "mediaentry.h"
#include "mediakind.h"
#include "preferences.h"
#include "thumbnailer.h"
#include "thumbservice.h"
#include "timetext.h"

namespace owl::media::thumbs {

namespace {

/**
 * As in the Image Board Helper: slideStep 10 (a jump of 10%: 0%, 10% … 90%),
 * slideDwell 0.2 s, SLIDE_WAIT_MS and SLIDE_TICK_MS.
 */
constexpr int kScenes = 10;
constexpr qint64 kDwellMs = 200;
constexpr qint64 kWaitMs = 1000;
constexpr int kTickMs = 50;
/** The thumbnails' size. */
constexpr int kWidth = 320;
constexpr int kHeight = 180;

}  // namespace

ScenePreview::ScenePreview(QObject* parent) : QObject(parent) {
  places_timer_.setSingleShot(true);
  places_timer_.setInterval(static_cast<int>(HoldPlaces::kLifeMs));
  connect(&places_timer_, &QTimer::timeout, this, [this] {
    if (!places_.expire(QDateTime::currentMSecsSinceEpoch())) return;
    for (const QUrl& source : lifted_.sources()) {
      if (placeOf(source) < 0) lifted_.drop(source);
    }
    ++places_changed_;
    emit placesChanged();
  });
  connect(&lifted_, &LiftedFrames::settled, this, [this] {
    notePlaces();
    stop();
  });
  pool_.setMaxThreadCount(1);
  timer_.setInterval(kTickMs);
  connect(&timer_, &QTimer::timeout, this, &ScenePreview::tick);
}

ScenePreview::~ScenePreview() {
  ++generation_;  // A grab in progress stops after its current frame.
  pool_.clear();
  pool_.waitForDone();
}

QUrl ScenePreview::frame() const {
  return shown_ < 0
             ? QUrl()
             : QUrl::fromLocalFile(Thumbnailer::sceneFileFor(source_, shown_));
}

qreal ScenePreview::position() const {
  return shown_ < 0 ? 0 : static_cast<qreal>(shown_) / kScenes;
}

QString ScenePreview::time() const {
  if (shown_ < 0 || duration_ms_ <= 0) return QString();
  return owl::presentation::ui::clockText(duration_ms_ * shown_ / kScenes) +
         QStringLiteral(" / ") + owl::presentation::ui::clockText(duration_ms_);
}

void ScenePreview::start(const QUrl& source) {
  stop();
  if (owl::media::formats::mediaKindOf(owl::library::database::sources::nameOf(
          source)) != owl::media::formats::MediaKind::kVideo) {
    return;
  }
  // The decoder is this preview's while it runs: no thumbnail starts
  // (ThumbService), as the IBH lends a cover's decoder to its previews.
  if (ThumbService* thumbs = ThumbService::instance()) {
    thumbs->borrowDecoder();
    borrowed_ = true;
  }
  source_ = source;
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  playing_ = prefs && prefs->previewPlays(main_playing_);
  if (playing_) {
    // QML's player decodes it: no scenes to grab.
    emit sourceChanged();
    return;
  }
  ready_.fill(false, kScenes);
  QList<int> missing;
  for (int scene = 0; scene < kScenes; ++scene) {
    ready_[scene] = QFileInfo::exists(Thumbnailer::sceneFileFor(source, scene));
    if (!ready_[scene]) missing.append(scene);
  }
  duration_ms_ = durations_.value(source, -1);
  shown_ = -1;
  next_ = 0;  // Always from 00:00.
  clock_.start();
  timer_.start();
  emit sourceChanged();
  if (!missing.isEmpty() || duration_ms_ <= 0) {
    const int generation = generation_;
    owl::external::qt::async::start(pool_, "scene preview",
                                    [this, source, missing, generation] {
                                      grab(source, missing, generation);
                                    });
  }
  tick();  // A cached first scene shows at once.
}

void ScenePreview::keepPlace(const QUrl& source, qint64 position_ms) {
  places_.keep(source, position_ms, QDateTime::currentMSecsSinceEpoch());
  notePlaces();
  emit placeKept(source, position_ms);
}

void ScenePreview::liftedAt(const QUrl& source, qint64 position_ms) {
  if (places_.keepLifted(source, position_ms,
                         QDateTime::currentMSecsSinceEpoch())) {
    notePlaces();
  }
}

void ScenePreview::forgetPlace(const QUrl& source) {
  places_.forget(source);
  lifted_.drop(source);
  notePlaces();
}

void ScenePreview::stopOn(QQuickItem* picture) {
  if (lifted_.taking()) return;  // Asked already.
  if (source_.isEmpty() || placeOf(source_) < 0) {
    stop();
    return;
  }
  lifted_.take(picture, source_);
}

QUrl ScenePreview::liftedFrame(const QUrl& source) const {
  return placeOf(source) < 0 ? QUrl() : lifted_.of(source);
}

qint64 ScenePreview::placeOf(const QUrl& source) const {
  return places_.at(source, QDateTime::currentMSecsSinceEpoch());
}

void ScenePreview::notePlaces() {
  ++places_changed_;
  emit placesChanged();
  // From the newest on: an older one's mark may outstay its minute a while,
  // placeOf() doesn't.
  places_timer_.start();
}

void ScenePreview::setMainPlaying(bool playing) {
  if (playing == main_playing_) return;
  main_playing_ = playing;
  emit mainPlayingChanged();
}

void ScenePreview::stop() {
  ++generation_;
  lifted_.abandon();
  pool_.clear();  // A grab still queued never starts.
  timer_.stop();
  if (std::exchange(borrowed_, false)) {
    if (ThumbService* thumbs = ThumbService::instance()) {
      thumbs->returnDecoder();
    }
  }
  if (source_.isEmpty()) return;
  source_.clear();
  playing_ = false;
  shown_ = -1;
  emit sourceChanged();
  emit frameChanged();
}

void ScenePreview::grab(const QUrl& source, const QList<int>& missing,
                        int generation) {
  FrameGrabber grabber(source);
  const qint64 duration = grabber.durationMs();
  if (duration <= 0) return;
  QMetaObject::invokeMethod(
      this,
      [this, source, duration, generation] {
        durations_.insert(source, duration);
        if (generation != generation_) return;
        duration_ms_ = duration;
        emit frameChanged();  // The time.
      },
      Qt::QueuedConnection);
  for (const int scene : missing) {
    if (generation != generation_) return;  // Stopped, or another video.
    if (!grabber.writeFrame(duration * scene / kScenes,
                            Thumbnailer::sceneFileFor(source, scene), kWidth,
                            kHeight)) {
      continue;
    }
    QMetaObject::invokeMethod(
        this,
        [this, scene, generation] {
          if (generation != generation_) return;
          ready_[scene] = true;
          tick();
        },
        Qt::QueuedConnection);
  }
}

void ScenePreview::show(int scene) {
  shown_ = scene;
  next_ = (scene + 1) % kScenes;
  clock_.restart();
  emit frameChanged();
}

void ScenePreview::tick() {
  if (source_.isEmpty()) return;
  const qint64 since = clock_.elapsed();
  if (shown_ >= 0 && since < kDwellMs) return;
  if (ready_[next_]) {
    show(next_);
    return;
  }
  // Still missing: after a while, the scenes after it go ahead.
  const qint64 late = shown_ < 0 ? since : since - kDwellMs;
  if (late < kWaitMs) return;
  for (int step = 1; step < kScenes; ++step) {
    const int scene = (next_ + step) % kScenes;
    if (ready_[scene]) {
      show(scene);
      return;
    }
  }
}

double ScenePreview::fps() const {
  const ThumbService* thumbs = ThumbService::instance();
  return thumbs && !source_.isEmpty() ? thumbs->facts(source_).fps : 0;
}

}  // namespace owl::media::thumbs

#include "moc_scenepreview.cpp"  // IWYU pragma: keep
