// SPDX-License-Identifier: BSD-3-Clause

#include "liftedframes.h"

#include <QQuickWindow>
#include <QSize>
#include <utility>

namespace owl::media::thumbs {

LiftedFrames::LiftedFrames(QObject* parent) : QObject(parent) {
  wait_.setSingleShot(true);
  wait_.setInterval(kWaitMs);
  connect(&wait_, &QTimer::timeout, this, &LiftedFrames::settle);
}

void LiftedFrames::take(QQuickItem* picture, const QUrl& source) {
  abandon();
  source_ = source;
  if (picture != nullptr && picture->window() != nullptr) {
    // In the screen's pixels, not in dp.
    const QSize size =
        (picture->size() * picture->window()->effectiveDevicePixelRatio())
            .toSize();
    if (!size.isEmpty()) taking_ = picture->grabToImage(size);
  }
  if (taking_) {
    connect(taking_.data(), &QQuickItemGrabResult::ready, this,
            &LiftedFrames::settle);
  }
  // None to wait for: settled() still comes after take() returned.
  wait_.start(taking_ ? kWaitMs : 0);
}

void LiftedFrames::abandon() {
  wait_.stop();
  if (taking_) taking_->disconnect(this);
  taking_.reset();
}

QUrl LiftedFrames::of(const QUrl& source) const {
  const auto frame = frames_.constFind(source);
  return frame == frames_.cend() ? QUrl() : frame.value()->url();
}

void LiftedFrames::settle() {
  const QSharedPointer<QQuickItemGrabResult> came = std::exchange(taking_, {});
  wait_.stop();
  if (came) {
    came->disconnect(this);
    if (!came->image().isNull()) frames_.insert(source_, came);
  }
  emit settled();
}

}  // namespace owl::media::thumbs

#include "moc_liftedframes.cpp"  // IWYU pragma: keep
