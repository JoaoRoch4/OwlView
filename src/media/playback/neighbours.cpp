// SPDX-License-Identifier: BSD-3-Clause

#include "neighbours.h"

#include "mediaentry.h"
#include "mediakind.h"
#include "thumbservice.h"

namespace owl::media::playback {

namespace {

enum class Warm { kNothing, kPicture, kCover };

/** How an entry is warmed up, by its name. */
Warm warmOf(const QUrl& source) {
  if (source.isEmpty()) return Warm::kNothing;
  const QString name = owl::library::database::sources::nameOf(source);
  if (owl::media::formats::mediaKindOf(name) !=
      owl::media::formats::MediaKind::kImage) {
    return Warm::kCover;
  }
  return owl::media::formats::isVectorImage(name) ? Warm::kNothing
                                                  : Warm::kPicture;
}

}  // namespace

Neighbours::Neighbours(QObject* parent) : QObject(parent) {}

void Neighbours::setQueue(owl::library::playlist::PlayQueue* queue) {
  for (const QMetaObject::Connection& connection : connections_) {
    disconnect(connection);
  }
  connections_.clear();
  queue_ = queue;
  if (queue_) {
    using owl::library::playlist::PlayQueue;
    connections_ = {
        connect(queue_, &PlayQueue::currentIndexChanged, this,
                &Neighbours::repick),
        connect(queue_, &PlayQueue::rowsInserted, this, &Neighbours::refresh),
        connect(queue_, &PlayQueue::rowsRemoved, this, &Neighbours::refresh),
        connect(queue_, &PlayQueue::rowsMoved, this, &Neighbours::refresh),
        connect(queue_, &PlayQueue::modelReset, this, &Neighbours::repick),
    };
  }
  repick();
}

void Neighbours::setShuffle(bool shuffle) {
  if (shuffle == shuffle_) return;
  shuffle_ = shuffle;
  repick();
}

void Neighbours::repick() {
  if (!queue_) {
    set({}, {});
    return;
  }
  set(pickAt(queue_->nextIndex()), pickAt(queue_->previousIndex()));
}

void Neighbours::refresh() {
  if (!queue_) return;
  // In order, the next one is wherever the rows put it now (an entry added
  // after the current one is the next); shuffled, the pick stays while it
  // is there, else another.
  const auto keep = [this](const Pick& pick, int fresh) {
    return shuffle_ && holds(pick) ? pickAt(pick.index) : pickAt(fresh);
  };
  set(keep(next_, queue_->nextIndex()),
      keep(previous_, queue_->previousIndex()));
}

int Neighbours::takeNext() const {
  if (!queue_) return -1;
  return holds(next_) ? next_.index : queue_->nextIndex();
}

int Neighbours::takePrevious() const {
  if (!queue_) return -1;
  return holds(previous_) ? previous_.index : queue_->previousIndex();
}

bool Neighbours::holds(const Pick& pick) const {
  return queue_ && pick.index >= 0 && pick.index < queue_->count() &&
         pick.index != queue_->currentIndex() &&
         queue_->source(pick.index) == pick.source;
}

Neighbours::Pick Neighbours::pickAt(int index) const {
  if (!queue_ || index < 0 || index >= queue_->count()) return {};
  return {index, queue_->source(index)};
}

QUrl Neighbours::pictureOf(const Pick& pick) {
  return warmOf(pick.source) == Warm::kPicture ? pick.source : QUrl();
}

QUrl Neighbours::coverOf(const Pick& pick) {
  return warmOf(pick.source) == Warm::kCover
             ? owl::media::thumbs::ThumbService::imageUrl(pick.source)
             : QUrl();
}

void Neighbours::set(Pick next, Pick previous) {
  next_ = std::move(next);
  previous_ = std::move(previous);
  emit changed();
}

}  // namespace owl::media::playback

#include "moc_neighbours.cpp"  // IWYU pragma: keep
