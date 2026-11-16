// SPDX-License-Identifier: BSD-3-Clause

#include "previewrub.h"

#include <QtMath>
#include <algorithm>

namespace {

// The Image Board Helper's SCRUB_SLOP, RUB_SPAN_S and RUB_REST_MS.
constexpr qreal kTremblePx = 8;
constexpr qint64 kMaxSpanMs = 120'000;
constexpr int kRestMs = 250;
// A seek decodes from the keyframe before it: one at a time, about.
constexpr int kSeekIntervalMs = 100;
// Short of the very end, where a player stops instead of showing a frame.
constexpr qint64 kEndMarginMs = 50;

}  // namespace

PreviewRub::PreviewRub(QObject* parent) : QObject(parent) {
  seek_timer_.setSingleShot(true);
  seek_timer_.setInterval(kSeekIntervalMs);
  connect(&seek_timer_, &QTimer::timeout, this, [this] {
    if (seek_pending_ && active_) seekNow();
  });
  rest_timer_.setSingleShot(true);
  rest_timer_.setInterval(kRestMs);
  connect(&rest_timer_, &QTimer::timeout, this, [this] {
    if (!active_) return;
    seek_timer_.stop();
    seek_pending_ = false;
    from_x_ = last_x_;
    setActive(false);
    emit rested(target_);
  });
}

void PreviewRub::setSpan(qreal span) {
  if (span == span_) return;
  span_ = span;
  emit spanChanged();
}

void PreviewRub::setDuration(qint64 duration) {
  if (duration == duration_) return;
  duration_ = duration;
  emit durationChanged();
}

void PreviewRub::setPosition(qint64 position) {
  if (position == position_) return;
  position_ = position;
  emit positionChanged();
}

void PreviewRub::press(qreal x) {
  seek_timer_.stop();
  rest_timer_.stop();
  seek_pending_ = false;
  from_x_ = x;
  last_x_ = x;
  setActive(false);
}

void PreviewRub::move(qreal x) {
  last_x_ = x;
  if (duration_ <= 0) return;
  if (!active_) {
    if (qAbs(x - from_x_) <= kTremblePx) return;
    // From here: the tremble's travel doesn't count.
    from_x_ = x;
    from_ms_ = position_;
    setActive(true);
    emit begun();
  }
  const qreal span = span_ > 0 ? span_ : 1;
  const auto moved = static_cast<qint64>(
      std::llround((x - from_x_) / span *
                   static_cast<qreal>(std::min(duration_, kMaxSpanMs))));
  const qint64 target =
      std::clamp(from_ms_ + moved, qint64{0},
                 std::max<qint64>(0, duration_ - kEndMarginMs));
  if (target != target_) {
    target_ = target;
    emit targetChanged();
  }
  if (seek_timer_.isActive()) {
    seek_pending_ = true;
  } else {
    seekNow();
  }
  rest_timer_.start();
}

void PreviewRub::lift() {
  seek_timer_.stop();
  rest_timer_.stop();
  seek_pending_ = false;
  if (!active_) return;
  setActive(false);
  emit lifted(target_);
}

void PreviewRub::setActive(bool active) {
  if (active == active_) return;
  active_ = active;
  emit activeChanged();
}

void PreviewRub::seekNow() {
  seek_pending_ = false;
  emit seekRequested(target_);
  seek_timer_.start();
}

#include "moc_previewrub.cpp"  // IWYU pragma: keep
