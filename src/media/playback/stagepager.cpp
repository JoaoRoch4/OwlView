// SPDX-License-Identifier: BSD-3-Clause

#include "stagepager.h"

#include <algorithm>
#include <cmath>

namespace owl::media::playback {

void StagePager::setEnabled(bool enabled) {
  if (enabled == enabled_) return;
  enabled_ = enabled;
  if (!enabled_) rest();
  emit enabledChanged();
}

void StagePager::setPicture(bool picture) {
  if (picture == picture_) return;
  picture_ = picture;
  emit pictureChanged();
}

void StagePager::setWidth(qreal width) {
  if (width == width_) return;
  width_ = width;
  emit sizeChanged();
}

void StagePager::setHeight(qreal height) {
  if (height == height_) return;
  height_ = height;
  emit sizeChanged();
}

void StagePager::setHasNext(bool has) {
  if (has == has_next_) return;
  has_next_ = has;
  emit aroundChanged();
}

void StagePager::setHasPrevious(bool has) {
  if (has == has_previous_) return;
  has_previous_ = has;
  emit aroundChanged();
}

void StagePager::setPosition(qreal position) {
  if (position == position_) return;
  position_ = position;
  emit moved();
}

bool StagePager::drag(qreal dx, qreal dy) {
  if (!enabled_ || settling_) return holding_;
  if (!holding_) {
    if (std::hypot(dx, dy) < kSlop) return false;
    const bool down = std::abs(dy) > std::abs(dx) * 1.2;
    const bool across = std::abs(dx) > std::abs(dy) * 1.2;
    if (!down && !(across && picture_)) return false;
    vertical_ = down;
    holding_ = true;
  }
  // From where it was taken, not a jump of the slop.
  const qreal along = vertical_ ? dy : dx;
  const qreal gone =
      std::copysign(std::max(std::abs(along) - kSlop, 0.0), along);
  // Up, or to the left, brings the next.
  const int side = gone < 0 ? 1 : gone > 0 ? -1 : 0;
  const qreal limit = extent();
  position_ = side == 0   ? 0
              : has(side) ? std::clamp(gone, -limit, limit)
                          : gone * kResist;
  side_ = side != 0 && has(side) ? side : 0;
  emit moved();
  return true;
}

void StagePager::release(int ms) {
  if (!holding_) return;
  holding_ = false;
  const qreal gone = std::abs(position_);
  const bool turns = side_ != 0 && (gone > extent() * kTurnShare ||
                                    (ms < kFlickMs && gone > kFlick));
  settleAt(turns ? -side_ * extent() : 0);
}

void StagePager::cancel() {
  if (!holding_) return;
  holding_ = false;
  settleAt(0);
}

bool StagePager::turn(int step, bool vertical) {
  if (!enabled_ || holding_ || settling_ || !has(step)) return false;
  vertical_ = vertical;
  if (extent() <= 0) return false;
  side_ = step > 0 ? 1 : -1;
  settleAt(-side_ * extent());
  return true;
}

void StagePager::arrive() {
  if (!settling_) return;
  const int step = goal_ == 0 ? 0 : side_;
  // The new one is on show before this one is back in its place: the same
  // frame, nothing seen of the change.
  if (step != 0) emit turned(step);
  rest();
}

void StagePager::settleAt(qreal goal) {
  goal_ = goal;
  settling_ = true;
  emit moved();
  emit settlingChanged();
}

void StagePager::rest() {
  const bool was = settling_;
  holding_ = false;
  settling_ = false;
  side_ = 0;
  position_ = 0;
  goal_ = 0;
  emit moved();
  if (was) emit settlingChanged();
}

}  // namespace owl::media::playback

#include "moc_stagepager.cpp"  // IWYU pragma: keep
