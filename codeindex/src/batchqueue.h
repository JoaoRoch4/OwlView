// SPDX-License-Identifier: BSD-3-Clause

// The readers' batches on their way to the one writer.

#ifndef CODEINDEX_BATCHQUEUE_H
#define CODEINDEX_BATCHQUEUE_H

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>
#include <stop_token>
#include <utility>

#include "batch.h"

namespace codeindex {

/**
 * A bounded queue of batches. A reader that finds it full waits, so a slow
 * database holds the parses back instead of piling their rows up in memory.
 * Nothing enters after a stop: a batch parsed past it is dropped, and its
 * unit is read again by the next run.
 */
class BatchQueue {
 public:
  /** At most `capacity` batches waiting (2 per reader). */
  explicit BatchQueue(std::size_t capacity) : capacity_(capacity) {}

  BatchQueue(const BatchQueue&) = delete;
  BatchQueue& operator=(const BatchQueue&) = delete;

  /** Adds the batch once there is room; false (dropped) after a stop. */
  bool push(Batch batch, const std::stop_token& stop) {
    std::unique_lock lock(mutex_);
    room_.wait(lock, stop, [this] { return batches_.size() < capacity_; });
    if (stop.stop_requested()) {
      return false;
    }
    batches_.push_back(std::move(batch));
    ready_.notify_one();
    return true;
  }

  /** The oldest batch, or nothing when none came within `wait`. */
  std::optional<Batch> pop(std::chrono::milliseconds wait) {
    std::unique_lock lock(mutex_);
    if (!ready_.wait_for(lock, wait, [this] { return !batches_.empty(); })) {
      return std::nullopt;
    }
    Batch batch = std::move(batches_.front());
    batches_.pop_front();
    room_.notify_one();
    return batch;
  }

 private:
  std::mutex mutex_;
  std::condition_variable_any room_;
  std::condition_variable ready_;
  std::deque<Batch> batches_;
  std::size_t capacity_;
};

}  // namespace codeindex

#endif  // CODEINDEX_BATCHQUEUE_H
