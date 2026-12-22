// SPDX-License-Identifier: BSD-3-Clause

#include "modalthread.h"

#include <owl/external/qt/async/thread.h>

#include <QThreadPool>
#include <memory>
#include <utility>

namespace owl::core {

namespace {

/** Joins the closed modals' threads, off the GUI thread. */
QThreadPool& closing() {
  static QThreadPool pool;
  return pool;
}

}  // namespace

void ModalThread::open() {
  if (!worker_) {
    worker_ =
        std::make_unique<owl::async::Worker>(name_, owl::async::Worker::kKeep);
  }
}

void ModalThread::close() {
  if (!worker_) return;
  // A thread that never started or is idle ends here at once.
  owl::external::qt::async::start(
      closing(), "end a modal's thread",
      [worker = std::move(worker_)]() mutable { worker.reset(); },
      owl::async::kNoLimit);
}

void ModalThread::post(owl::async::Task task) {
  open();
  static_cast<void>(worker_->post(std::move(task)));
}

void ModalThread::finishAll() { closing().waitForDone(); }

}  // namespace owl::core
