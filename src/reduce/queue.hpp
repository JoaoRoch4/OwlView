// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/queue.hpp).

#pragma once

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>
#include <stop_token>

namespace vreduce {

// A queue between two pipeline stages. A full queue makes the producer wait
// (backpressure), close() lets the consumer drain what is left, and a stop
// request wakes both sides.
template <class T>
class BoundedQueue {
 public:
  explicit BoundedQueue(std::size_t capacity = 8) : capacity_(capacity) {}

  /** Waits while full. False when the queue is closed or stop is requested. */
  bool push(T item, const std::stop_token& st) {
    std::unique_lock lock(mutex_);
    not_full_.wait(lock, st,
                   [&] { return closed_ || items_.size() < capacity_; });
    if (st.stop_requested() || closed_) return false;
    items_.push_back(std::move(item));
    not_empty_.notify_one();
    return true;
  }

  /**
   * Waits while empty and open. nullopt once closed and drained, or when stop
   * is requested.
   */
  std::optional<T> pop(const std::stop_token& st) {
    std::unique_lock lock(mutex_);
    not_empty_.wait(lock, st, [&] { return closed_ || !items_.empty(); });
    if (st.stop_requested() || items_.empty()) return std::nullopt;
    T item = std::move(items_.front());
    items_.pop_front();
    not_full_.notify_one();
    return item;
  }

  /** No more pushes; pops drain what is queued. */
  void close() {
    std::scoped_lock lock(mutex_);
    closed_ = true;
    not_full_.notify_all();
    not_empty_.notify_all();
  }

  std::size_t size() const {
    std::scoped_lock lock(mutex_);
    return items_.size();
  }

 private:
  mutable std::mutex mutex_;
  std::condition_variable_any not_full_, not_empty_;
  std::deque<T> items_;
  std::size_t capacity_;
  bool closed_ = false;
};

}  // namespace vreduce
