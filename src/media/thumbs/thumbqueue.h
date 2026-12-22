// SPDX-License-Identifier: BSD-3-Clause

#ifndef THUMBQUEUE_H
#define THUMBQUEUE_H

#include <QHash>
#include <QString>
#include <algorithm>
#include <deque>

namespace owl::media::thumbs {

/** ThumbService's decoding threads (its header says what each one makes). */
enum class Lane { kAll, kNoDecoder, kAhead };

/**
 * Whether lane takes a request that needs the video decoder or not: only
 * kAll has it. The one rule for both "is there work" and "take it": the two
 * had one each, kAhead woke for a video it then refused, and the app fell
 * (the phone, 2026-12-22).
 */
constexpr bool laneTakes(Lane lane, bool needs_decoder) {
  return lane == Lane::kAll || !needs_decoder;
}

/**
 * The order in which ThumbService's decoding thread makes the pictures it
 * was asked for, by key (the user's request of 2026-11-18: "dá prioridade
 * aos blocos que estão sendo exibidos no momento", as the Image Board
 * Helper only mounts a cover for a card on screen). In front, the frames on
 * screen with no picture yet (raise(), from SceneThumbnail), in the order
 * they came on screen, which is a list's own, top to bottom; behind them,
 * every other request in the order it came. Until then it was all newest
 * first, and a list asks for the frames it keeps ready below the screen
 * (ListView.cacheBuffer) after the ones on it, while QML's reader thread
 * hands its own jobs over newest first too: the farthest were made first,
 * from the bottom up.
 * Not thread-safe: ThumbService keeps it under its mutex.
 */
class ThumbQueue {
 public:
  /** Raises whose request hasn't come are kept this many, the newest. */
  static constexpr int kMaxEarly = 64;

  /**
   * A request for key: behind the others, or among the raised ones, in the
   * order they were raised, when its frame was raised before QML's reader
   * thread handed the request over. That is the usual case: a list's
   * frames raise themselves as they are made, top to bottom, and the reader
   * hands their requests over newest first (2026-11-18, the thumbnails
   * still made from the bottom up while they took the requests' order).
   * One already waiting keeps its place.
   */
  void add(const QString& key) {
    if (contains(key)) return;
    if (const auto early = std::ranges::find(early_, key);
        early != early_.end()) {
      early_.erase(early);
      insertRaised(key);
      return;
    }
    order_.push_back(key);
  }

  /**
   * key's frame is on screen with no picture: behind the frames raised
   * before it, ahead of every other. One raised already keeps its place.
   */
  void raise(const QString& key) {
    if (raised_at_.contains(key)) return;
    raised_at_.insert(key, ++raises_);
    const auto at = std::ranges::find(order_, key);
    if (at == order_.end()) {
      early_.push_back(key);
      if (early_.size() > kMaxEarly) {
        raised_at_.remove(early_.front());
        early_.pop_front();
      }
      return;
    }
    order_.erase(at);
    insertRaised(key);
  }

  /**
   * key's frame left the screen (into the list's buffer): an ordinary
   * request again, first among them, as it is the closest to the screen.
   */
  void lower(const QString& key) {
    if (!raised_at_.remove(key)) return;
    std::erase(early_, key);
    const auto at = std::ranges::find(order_, key);
    if (at == order_.end() || at - order_.begin() >= raised_) return;
    order_.erase(at);
    --raised_;
    order_.insert(order_.begin() + raised_, key);
  }

  /** Not wanted any more (its frame scrolled away before its turn). */
  void remove(const QString& key) {
    const auto at = std::ranges::find(order_, key);
    if (at == order_.end()) return;
    if (at - order_.begin() < raised_) {
      --raised_;
      raised_at_.remove(key);
    }
    order_.erase(at);
  }

  /** The next key to make; empty when none waits. */
  QString take() {
    if (order_.empty()) return {};
    QString key = std::move(order_.front());
    order_.pop_front();
    if (raised_ > 0) {
      --raised_;
      raised_at_.remove(key);
    }
    return key;
  }

  /**
   * The first key, in take()'s order, that fits; empty when none does. The
   * others keep their places (ThumbService's second decoding thread takes
   * only what needs no decoder, 2026-12-15).
   */
  template <typename Fits>
  QString takeIf(Fits&& fits) {
    const auto at = std::ranges::find_if(order_, fits);
    if (at == order_.end()) return {};
    QString key = std::move(*at);
    if (at - order_.begin() < raised_) {
      --raised_;
      raised_at_.remove(key);
    }
    order_.erase(at);
    return key;
  }

  bool contains(const QString& key) const {
    return std::ranges::find(order_, key) != order_.end();
  }
  bool empty() const { return order_.empty(); }
  qsizetype raisedCount() const { return raised_; }
  qsizetype size() const { return static_cast<qsizetype>(order_.size()); }

 private:
  /** Into the raised ones, by when it was raised. */
  void insertRaised(const QString& key) {
    const quint64 when = raised_at_.value(key);
    auto at = order_.begin();
    while (at - order_.begin() < raised_ && raised_at_.value(*at) < when) {
      ++at;
    }
    order_.insert(at, key);
    ++raised_;
  }

  std::deque<QString> order_; /**< The raised ones, then the rest. */
  qsizetype raised_ = 0;      /**< How many of order_'s first are raised. */
  std::deque<QString> early_; /**< Raised before their request, oldest first. */
  /** When each raised key (in order_ or early_) was raised: raises_ then. */
  QHash<QString, quint64> raised_at_;
  quint64 raises_ = 0;
};

}  // namespace owl::media::thumbs

#endif  // THUMBQUEUE_H
