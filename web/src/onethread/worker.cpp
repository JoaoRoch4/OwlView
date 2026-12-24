// SPDX-License-Identifier: BSD-3-Clause

/**
 * @file
 * owl::async::Worker (owl-stl) in a page, which has one thread: a task runs
 * as it is posted, as on a worker that is closed. In place of owl-stl's
 * src/async/worker.cpp.
 */

#include "owl/async/worker.h"

namespace owl::async {

Worker::Worker(std::chrono::milliseconds linger) : Worker("worker", linger) {}
Worker::Worker(std::string_view name, std::chrono::milliseconds linger)
    : linger_(linger), name_(name) {}
Worker::~Worker() = default;

Posted Worker::post(Task task) {
  task();
  return Posted::kRanHere;
}

bool Worker::running() const { return false; }
bool Worker::on_worker() const { return true; }
void Worker::flush() {}
void Worker::stop() {}
void Worker::close() {}

}  // namespace owl::async
