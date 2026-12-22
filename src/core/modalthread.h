// SPDX-License-Identifier: BSD-3-Clause

#ifndef MODALTHREAD_H
#define MODALTHREAD_H

#include <owl/async/task.h>
#include <owl/async/worker.h>

#include <memory>
#include <string>
#include <string_view>

namespace owl::core {

/**
 * A modal's own thread (the user, 2026-12-22: "já cria uma thread logo
 * quando você abre um modal e quando você fecha ela é destruída"): open()
 * makes it, close() ends it, and what the modal has to read or write runs
 * there, in order. close() never waits for the work under way (a slow link
 * takes seconds): the thread goes to a pool that joins it, so a task touches
 * nothing of the modal's, and its answer goes to the application object with
 * a QPointer. finishAll() waits for those: main() calls it before what the
 * tasks use (the database) goes.
 */
class ModalThread {
 public:
  /** name is the thread's, for the watchdog and the log. */
  explicit ModalThread(std::string_view name) : name_(name) {}
  ~ModalThread() { close(); }
  ModalThread(const ModalThread&) = delete;
  ModalThread& operator=(const ModalThread&) = delete;

  /** The modal opened: a thread from here on; the same one while open. */
  void open();
  /** The modal closed: the thread ends once its work under way has. */
  void close();
  bool isOpen() const { return worker_ != nullptr; }
  /** Runs task on the modal's thread, opening it if need be. */
  void post(owl::async::Task task);

  /** Until every thread of a closed modal has ended. */
  static void finishAll();

 private:
  std::string name_;
  std::unique_ptr<owl::async::Worker> worker_;
};

}  // namespace owl::core

#endif  // MODALTHREAD_H
