// SPDX-License-Identifier: BSD-3-Clause

#include "seekpreview.h"

#include <QFileInfo>
#include <QMetaObject>
#include <QMutexLocker>
#include <QString>
#include <memory>

#include "framegrabber.h"
#include "mediaentry.h"
#include "mediakind.h"
#include "thumbnailer.h"
#include "thumbservice.h"

namespace owl::media::thumbs {

namespace {

/**
 * The thumbnails' size: twice the bubble's 256 x 144 dp (the phone's 2x
 * screen). 320 x 180 until 2026-10-25 (Thumbnailer::seekFileFor's name
 * changed with it).
 */
constexpr int kWidth = 512;
constexpr int kHeight = 288;

}  // namespace

SeekPreview::SeekPreview(QObject* parent) : QObject(parent) {
  thread_ = owl::async::thread<QThread>::create("seek", [this] { run(); });
  thread_->start();
}

SeekPreview::~SeekPreview() {
  {
    const QMutexLocker lock(&mutex_);
    quit_ = true;
  }
  wake_.wakeOne();
  thread_.reset();  // Its grab ends first: it posts back to this.
}

void SeekPreview::setSource(const QUrl& source) {
  if (source == source_) return;
  source_ = source;
  emit sourceChanged();
  clear();
}

void SeekPreview::request(qint64 ms) {
  if (owl::media::formats::mediaKindOf(owl::library::database::sources::nameOf(
          source_)) != owl::media::formats::MediaKind::kVideo) {
    return;
  }
  // The decoder is this preview's while a finger drags: no thumbnail starts
  // (ThumbService).
  if (!active_) {
    if (ThumbService* thumbs = ThumbService::instance()) {
      thumbs->borrowDecoder();
    }
  }
  active_ = true;
  {
    const QMutexLocker lock(&mutex_);
    wanted_source_ = source_;
    wanted_ms_ = qMax<qint64>(0, ms);
  }
  wake_.wakeOne();
}

void SeekPreview::clear() {
  if (active_) {
    if (ThumbService* thumbs = ThumbService::instance()) {
      thumbs->returnDecoder();
    }
  }
  active_ = false;
  if (!frame_.isEmpty()) {
    frame_.clear();
    emit frameChanged();
  }
  {
    const QMutexLocker lock(&mutex_);
    wanted_ms_ = -1;
    release_ = true;
  }
  wake_.wakeOne();
}

void SeekPreview::run() {
  std::unique_ptr<FrameGrabber> grabber;
  QUrl open;  // What grabber reads.
  for (;;) {
    QUrl source;
    qint64 ms = -1;
    {
      QMutexLocker lock(&mutex_);
      while (!quit_ && !release_ && wanted_ms_ < 0) wake_.wait(&mutex_);
      if (quit_) return;
      if (release_) {
        release_ = false;
        grabber.reset();
        open.clear();
        continue;
      }
      source = wanted_source_;
      ms = wanted_ms_;
      wanted_ms_ = -1;
    }
    const owl::async::Busy busy("seek preview");
    const qint64 second = ms / 1000;
    const QString file = Thumbnailer::seekFileFor(source, second);
    if (!QFileInfo::exists(file)) {
      if (source != open) {
        grabber = std::make_unique<FrameGrabber>(source);
        open = source;
      }
      if (!grabber->writeFrame(second * 1000, file, kWidth, kHeight)) continue;
    }
    QMetaObject::invokeMethod(
        this,
        [this, source, file] {
          if (!active_ || source != source_) return;  // Ended, or another.
          frame_ = QUrl::fromLocalFile(file);
          emit frameChanged();
        },
        Qt::QueuedConnection);
  }
}

}  // namespace owl::media::thumbs

#include "moc_seekpreview.cpp"  // IWYU pragma: keep
