// SPDX-License-Identifier: BSD-3-Clause

#include "stillpicture.h"

#include <owl/external/qt/async/async.h>

#include <optional>
#include <utility>

#include "applogcalls.h"
// The app's own FFmpeg: on Android, and in the tests.
#ifdef OWL_SOFT_FRAMES
#include "sidereader.h"
#include "softframes.h"
#endif

namespace owl::media::playback {

namespace {

/** Times a link's size is waited for before it is left alone. */
constexpr int kTries = 5;

}  // namespace

StillPicture::StillPicture(QObject* parent) : QObject(parent) {
  timer_.setSingleShot(true);
  connect(&timer_, &QTimer::timeout, this, &StillPicture::begin);
}

StillPicture::~StillPicture() { stop(); }

void StillPicture::look(
    const QUrl& media,
    std::shared_ptr<owl::connection::web::StreamFetch> fetch) {
  stop();
  set(false);
  if (!fetch && !media.isLocalFile()) return;
  media_ = media;
  fetch_ = std::move(fetch);
  tries_ = 0;
  timer_.start(wait_ms_ >= 0 ? wait_ms_ : fetch_ ? kWebWaitMs : kFileWaitMs);
}

void StillPicture::forget() {
  stop();
  set(false);
}

void StillPicture::stop() {
  timer_.stop();
  media_.clear();
  fetch_.reset();
  if (!reading_) return;
  reading_->gone = true;
  if (reading_->side) reading_->side->hangUp();
  reading_.reset();
}

void StillPicture::set(bool still) {
  if (still == still_) return;
  still_ = still;
  emit changed();
}

void StillPicture::begin() {
#ifdef OWL_SOFT_FRAMES
  if (fetch_ && fetch_->look(0).size <= 0) {
    if (++tries_ < kTries) timer_.start();
    return;
  }
  reading_ = std::make_shared<Reading>();
  reading_->media = media_;
  if (fetch_) {
    reading_->side = std::make_shared<owl::connection::web::StreamSide>(
        std::exchange(fetch_, nullptr));
  }
  owl::external::qt::async::run(
      errand_, this,
      [reading = reading_]() -> std::optional<bool> {
        using owl::media::thumbs::SideReader;
        using owl::media::thumbs::SoftFrames;
        if (reading->gone) return std::nullopt;
        SoftFrames frames =
            reading->side
                ? SoftFrames(std::make_unique<SideReader>(reading->side))
                : SoftFrames(reading->media.toLocalFile(),
                             SoftFrames::Care::kQuick);
        return frames.isStill(reading->gone);
      },
      [this, reading = reading_](std::optional<bool> still) {
        if (reading != reading_) return;  // Of what played before.
        reading_.reset();
        if (!still.value_or(false)) return;
        owl::core::applog::info(owl::core::applog::kMedia,
                                "player: its picture stands still: heard, "
                                "not watched");
        set(true);
      });
#endif
}

}  // namespace owl::media::playback

#include "moc_stillpicture.cpp"  // IWYU pragma: keep
