// SPDX-License-Identifier: BSD-3-Clause

#include "stagestrip.h"

#include <QEasingCurve>
#include <algorithm>
#include <cmath>
#include <utility>

#include "longpicture.h"
#include "mediakind.h"
#include "thumbservice.h"

namespace owl::media::playback {

namespace {

using owl::library::MediaList;
namespace ItemKind = owl::media::formats::ItemKind;
using owl::media::thumbs::ThumbService;

/** Nearer than this to where it should be, it is there (rounding). */
constexpr qreal kThere = 0.5;
/** The finger's speed is what it did in its last ms. */
constexpr int kSpeedMs = 90;

}  // namespace

StageStrip::StageStrip(QObject* parent) : QAbstractListModel(parent) {
  running_.setStartValue(0.0);
  running_.setEndValue(1.0);
  running_.setEasingCurve(QEasingCurve::OutQuad);
  connect(&running_, &QVariantAnimation::valueChanged, this,
          [this](const QVariant& part) { runTo(part.toDouble()); });
  connect(&running_, &QVariantAnimation::finished, this, &StageStrip::arrive);
}

int StageStrip::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : static_cast<int>(items_.size());
}

QVariant StageStrip::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() >= items_.size()) return {};
  const Item& item = items_.at(index.row());
  switch (role) {
    case kRowRole:
      return item.row;
    case kPlaceRole:
      return item.place;
    case kPictureRole:
      return item.picture;
    case kCoverRole:
      return item.cover;
    case kLongRole:
      return item.tall;
    default:
      return {};
  }
}

QHash<int, QByteArray> StageStrip::roleNames() const {
  return {{kRowRole, "queueRow"},
          {kPlaceRole, "place"},
          {kPictureRole, "picture"},
          {kCoverRole, "cover"},
          {kLongRole, "tall"}};
}

void StageStrip::setQueue(owl::library::playlist::PlayQueue* queue) {
  if (queue == queue_) return;
  for (const QMetaObject::Connection& one : connections_) disconnect(one);
  connections_.clear();
  queue_ = queue;
  if (queue_) {
    using owl::library::playlist::PlayQueue;
    connections_ = {
        connect(queue_, &PlayQueue::currentIndexChanged, this,
                &StageStrip::currentMoved),
        connect(queue_, &PlayQueue::rowsInserted, this, &StageStrip::rest),
        connect(queue_, &PlayQueue::rowsRemoved, this, &StageStrip::rest),
        connect(queue_, &PlayQueue::rowsMoved, this, &StageStrip::rest),
        connect(queue_, &PlayQueue::modelReset, this, &StageStrip::rest),
        // A shape or a thumbnail that came.
        connect(queue_, &PlayQueue::dataChanged, this, &StageStrip::layAgain),
    };
  }
  rest();
  emit queueChanged();
}

void StageStrip::setEnabled(bool enabled) {
  if (enabled == enabled_) return;
  enabled_ = enabled;
  rest();
  emit enabledChanged();
}

void StageStrip::setVertical(bool vertical) {
  if (vertical == vertical_) return;
  vertical_ = vertical;
  rest();
  emit verticalChanged();
}

void StageStrip::setLocked(bool locked) {
  if (locked == locked_) return;
  locked_ = locked;
  if (locked_) {
    holding_ = false;
    halt();
  } else if (!settling_) {
    arrive();  // The zoom's fingers may have stopped it past an end.
  }
  emit lockedChanged();
}

void StageStrip::setWidth(qreal width) {
  if (width == width_) return;
  width_ = width;
  rest();
  emit frameChanged();
}

void StageStrip::setHeight(qreal height) {
  if (height == height_) return;
  height_ = height;
  layAgain();  // A video's bar under it: smaller than a picture's frame.
  emit frameChanged();
}

void StageStrip::setShownAspect(double aspect) {
  if (aspect == shown_aspect_) return;
  shown_aspect_ = aspect;
  layAgain();
  emit frameChanged();
}

void StageStrip::setSeeks(bool seeks) {
  if (seeks == seeks_) return;
  seeks_ = seeks;
  emit seeksChanged();
}

double StageStrip::aspectOf(int row) const {
  if (row == shown_ && shown_aspect_ > 0) return shown_aspect_;
  const double known =
      queue_->data(queue_->index(row), MediaList::kAspectRole).toDouble();
  // Until it is read: a video's usual shape, a phone's photo.
  const bool picture =
      queue_->data(queue_->index(row), MediaList::kKindRole).toInt() ==
      static_cast<int>(ItemKind::Image);
  return known > 0 ? known : picture ? 3.0 / 4 : 16.0 / 9;
}

bool StageStrip::isTall(int row) const {
  return queue_->data(queue_->index(row), MediaList::kKindRole).toInt() ==
             static_cast<int>(ItemKind::Image) &&
         isLongAspect(aspectOf(row));
}

QSizeF StageStrip::sizeOf(int row) const {
  const double aspect = aspectOf(row);
  const qreal across =
      isTall(row) ? width_ : std::min(width_, height_ * aspect);
  return {across, across / aspect};
}

qreal StageStrip::lengthOf(int row) const {
  const QSizeF size = sizeOf(row);
  return vertical_ ? size.height() : size.width();
}

StageStrip::Span StageStrip::shownSpan() const {
  const qreal length = lengthOf(shown_);
  // In the middle; one longer than the frame, from its top.
  return {.start = std::max((extent() - length) / 2, 0.0), .length = length};
}

StageStrip::Span StageStrip::spanOf(int row) const {
  Span span = shownSpan();
  for (int at = shown_ + 1; at <= row; ++at) {
    span = {.start = span.end(), .length = lengthOf(at)};
  }
  for (int at = shown_ - 1; at >= row; --at) {
    const qreal length = lengthOf(at);
    span = {.start = span.start - length, .length = length};
  }
  return span;
}

qreal StageStrip::most() const {
  // The first one where it would be at rest. Only near the end: a gallery of
  // thousands is not measured at each move.
  qreal back = 0;
  const qreal here = shownSpan().start;
  for (int row = shown_ - 1; row >= 0; --row) {
    back += lengthOf(row);
    if (back > std::abs(along_) + 60 * extent()) return back;
  }
  const qreal first = lengthOf(0);
  return std::max((extent() - first) / 2, 0.0) - (here - back);
}

qreal StageStrip::least() const {
  qreal end = shownSpan().end();
  for (int row = shown_ + 1; row < count(); ++row) {
    end += lengthOf(row);
    if (end > std::abs(along_) + 60 * extent()) return -end;
  }
  // The last one in the middle, or, longer than the frame, its end at the end.
  const qreal last = lengthOf(count() - 1);
  return extent() - std::max((extent() - last) / 2, 0.0) - end;
}

qreal StageStrip::within(qreal along) const {
  const qreal high = most();
  return std::clamp(along, std::min(least(), high), high);
}

int StageStrip::middle() const {
  const qreal centre = extent() / 2 - along_;
  Span span = shownSpan();
  int row = shown_;
  while (centre >= span.end() && row + 1 < count()) {
    ++row;
    span = {.start = span.end(), .length = lengthOf(row)};
  }
  while (centre < span.start && row > 0) {
    --row;
    const qreal length = lengthOf(row);
    span = {.start = span.start - length, .length = length};
  }
  return row;
}

StageStrip::Item StageStrip::itemAt(int row, const Span& span) const {
  const QSizeF size = sizeOf(row);
  const qreal side = vertical_ ? (width_ - size.width()) / 2
                               : std::max((height_ - size.height()) / 2, 0.0);
  Item item{.row = row,
            .place = vertical_ ? QRectF(QPointF(side, span.start), size)
                               : QRectF(QPointF(span.start, side), size),
            .picture = {},
            .cover = {},
            .tall = isTall(row)};
  const QUrl source = queue_->source(row);
  if (queue_->data(queue_->index(row), MediaList::kKindRole).toInt() ==
      static_cast<int>(ItemKind::Image)) {
    item.picture = source;
  } else {
    item.cover = ThumbService::imageUrl(source);
  }
  return item;
}

void StageStrip::lay() {
  QList<Item> items;
  if (enabled_ && queue_ && shown_ >= 0 && shown_ < count() && width_ > 0 &&
      height_ > 0) {
    // What the frame shows and a frame more each way, so a picture is decoded
    // before it comes in; two at the least.
    const qreal from = -along_ - extent();
    const qreal to = -along_ + 2 * extent();
    const int centre = middle();
    Span span = spanOf(centre);
    items.append(itemAt(centre, span));
    Span after = span;
    for (int row = centre + 1;
         row < count() && (after.end() < to || row <= centre + 2); ++row) {
      after = {.start = after.end(), .length = lengthOf(row)};
      items.append(itemAt(row, after));
    }
    Span before = span;
    for (int row = centre - 1;
         row >= 0 && (before.start > from || row >= centre - 2); --row) {
      const qreal length = lengthOf(row);
      before = {.start = before.start - length, .length = length};
      items.prepend(itemAt(row, before));
    }
  }
  if (items == items_) return;
  // The ones that stay keep their items on screen, and their pictures.
  const auto far = [&](const Item& had) {
    return items.isEmpty() || had.row < items.first().row ||
           had.row > items.last().row;
  };
  while (!items_.isEmpty() && far(items_.last())) {
    const int at = static_cast<int>(items_.size()) - 1;
    beginRemoveRows({}, at, at);
    items_.removeLast();
    endRemoveRows();
  }
  while (!items_.isEmpty() && far(items_.first())) {
    beginRemoveRows({}, 0, 0);
    items_.removeFirst();
    endRemoveRows();
  }
  qsizetype at = 0;
  QList<QUrl> fresh;
  for (const Item& item : items) {
    if (at < items_.size() && items_.at(at).row == item.row) {
      if (items_.at(at) != item) {
        items_[at] = item;
        const QModelIndex changed = index(static_cast<int>(at));
        emit dataChanged(changed, changed);
      }
    } else {
      beginInsertRows({}, static_cast<int>(at), static_cast<int>(at));
      items_.insert(at, item);
      endInsertRows();
      fresh.append(queue_->source(item.row));
    }
    ++at;
  }
  // Their shapes, for the ones never seen (dataChanged brings them).
  if (ThumbService* thumbs = ThumbService::instance();
      thumbs && !fresh.isEmpty())
    thumbs->want(fresh);
}

void StageStrip::layAgain() {
  // At rest, the one on show is in the middle, and is again. Else the one
  // there keeps its place on the screen: counted from the one on show, all
  // between the two would push it when a shape comes.
  if (along_ != 0) {
    const qreal centre = extent() / 2 - along_;
    const auto there = std::ranges::find_if(items_, [&](const Item& item) {
      return centre < (vertical_ ? item.place.bottom() : item.place.right());
    });
    if (there != items_.end() && there->row < count()) {
      shift((vertical_ ? there->place.top() : there->place.left()) -
            spanOf(there->row).start);
    }
  }
  lay();
  emit moved();
}

void StageStrip::shift(qreal by) {
  along_ += by;
  grabbed_ += by;
  from_ += by;
  goal_ += by;
}

bool StageStrip::drag(qreal dx, qreal dy, int ms) {
  if (!enabled_ || locked_ || shown_ < 0) return false;
  const qreal moved_by = vertical_ ? dy : dx;
  if (!holding_) {
    // A video's slow drag sideways is its seek's.
    const qreal other = vertical_ ? dx : dy;
    if (std::hypot(dx, dy) < kSlop ||
        std::abs(moved_by) <= std::abs(other) * 1.2 || (!vertical_ && seeks_)) {
      return false;
    }
    halt();
    holding_ = true;
    grabbed_ = along_;
    samples_.clear();
  }
  // From where it was taken, not a jump of the slop.
  const qreal gone =
      std::copysign(std::max(std::abs(moved_by) - kSlop, 0.0), moved_by);
  samples_.append({.ms = ms, .gone = gone});
  while (samples_.size() > 2 && samples_.first().ms < ms - kSpeedMs) {
    samples_.removeFirst();
  }
  const qreal wanted = grabbed_ + gone;
  const qreal inside = within(wanted);
  along_ = inside + (wanted - inside) * kResist;
  lay();
  emit moved();
  return true;
}

void StageStrip::release(int ms) {
  if (!holding_) return;
  holding_ = false;
  qreal speed = 0;  // px/s
  if (samples_.size() > 1 && ms - samples_.last().ms < kSpeedMs) {
    const int took = std::max(samples_.last().ms - samples_.first().ms, 1);
    speed = (samples_.last().gone - samples_.first().gone) * 1000 / took;
  }
  speed = std::clamp(speed, -top_speed_, top_speed_);
  const bool past = std::abs(within(along_) - along_) > kThere;
  if (past || std::abs(speed) < kStill || deceleration_ <= 0) {
    arrive();
    return;
  }
  const qreal goal =
      within(along_ + speed * std::abs(speed) / (2 * deceleration_));
  // At a constant deceleration, half the time at the first speed.
  settleAt(goal,
           static_cast<int>(2000 * std::abs(goal - along_) / std::abs(speed)));
}

void StageStrip::halt() {
  if (!settling_) return;
  running_.stop();
  settling_ = false;
  goal_ = along_;
  emit settlingChanged();
}

void StageStrip::arrive() {
  halt();
  if (!enabled_ || !queue_ || shown_ < 0 || holding_) return;
  const qreal inside = within(along_);
  if (std::abs(inside - along_) > kThere) {
    settleAt(inside, kGlideMs);
    return;
  }
  const int row = middle();
  if (row != shown_) emit chosen(row);
}

bool StageStrip::step(int by) {
  if (!enabled_ || locked_ || holding_ || shown_ < 0) return false;
  const int row = shown_ + by;
  if (row < 0 || row >= count()) return false;
  const Span span = spanOf(row);
  settleAt(std::max((extent() - span.length) / 2, 0.0) - span.start, kGlideMs);
  return true;
}

bool StageStrip::swiped(int by) {
  return (enabled_ && shown_ >= 0 && vertical_) || step(by);
}

void StageStrip::settleAt(qreal goal, int ms) {
  running_.stop();
  from_ = along_;
  goal_ = goal;
  if (!std::exchange(settling_, true)) emit settlingChanged();
  running_.setDuration(ms);
  running_.start();
}

void StageStrip::runTo(qreal part) {
  if (!settling_) return;
  along_ = part < 1 ? from_ + (goal_ - from_) * part : goal_;
  lay();
  emit moved();
}

void StageStrip::currentMoved() {
  if (!queue_) return;
  const int row = queue_->currentIndex();
  if (row == shown_) return;
  const bool near =
      enabled_ && shown_ >= 0 && row >= 0 && row < count() &&
      std::ranges::any_of(
          items_, [row](const Item& item) { return item.row == row; });
  if (!near) {
    rest();
    return;
  }
  // The same strip in the same place, counted from the new one: nothing on
  // screen moves, under a finger either.
  const qreal start = spanOf(row).start;
  halt();
  shown_ = row;
  shown_aspect_ = 0;  // The last one's.
  shift(start - shownSpan().start);
  // Not in the middle: the next button's, or the end of a video. There.
  const bool there = middle() == shown_;
  lay();
  emit moved();
  if (!there && !holding_) settleAt(0, kGlideMs);
}

void StageStrip::rest() {
  running_.stop();
  const bool was = settling_;
  shown_ = queue_ ? queue_->currentIndex() : -1;
  holding_ = false;
  settling_ = false;
  along_ = 0;
  goal_ = 0;
  lay();
  emit moved();
  if (was) emit settlingChanged();
}

}  // namespace owl::media::playback

#include "moc_stagestrip.cpp"  // IWYU pragma: keep
