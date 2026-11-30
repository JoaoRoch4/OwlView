// SPDX-License-Identifier: BSD-3-Clause

#ifndef CODEINDEX_MANAGEDTHREAD_H
#define CODEINDEX_MANAGEDTHREAD_H

#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

namespace codeindex {

/**
 * A worker thread that owns its loop (the idea of the user's ImGui program's
 * ManagedThread, without its watchdog and registry). The body runs once per
 * iteration until a stop is requested: by the body itself (a one-shot task),
 * by request_stop(), by the outer stop token, or by the destructor, which
 * then joins. A body that throws loses that iteration only: the error is
 * kept in errors() and the loop goes on. A body that waits must wait on the
 * stop token it gets (`std::condition_variable_any::wait(lock, stop, pred)`),
 * so a stop wakes it.
 */
class ManagedThread {
 public:
  /** How the thread is set up. */
  struct Config {
    std::string name; /**< The system's name for it, cut to 15 characters. */
  };

  /** One iteration; `self` publishes status or stops the thread. */
  using IterationFn =
      std::function<void(const std::stop_token&, ManagedThread&)>;

  /** Starts the thread; a stop of `outer` stops it too. */
  ManagedThread(Config config, IterationFn body, std::stop_token outer = {});
  /** Requests the stop and joins. */
  ~ManagedThread();

  ManagedThread(const ManagedThread&) = delete;
  ManagedThread& operator=(const ManagedThread&) = delete;
  ManagedThread(ManagedThread&&) = delete;
  ManagedThread& operator=(ManagedThread&&) = delete;

  /** Asks the loop to end after the iteration that is running. */
  void request_stop();
  /** Whether the thread is still there to join. */
  [[nodiscard]] bool joinable() const;
  /** Its name, as the system has it (15 characters at most). */
  [[nodiscard]] const std::string& name() const;
  /** Sets one entry of the status the body publishes. */
  void set_status(std::string key, std::string value);
  /** A copy of the status the body published. */
  [[nodiscard]] std::map<std::string, std::string> status() const;
  /** What the body threw, as `<name>: <what>`, oldest first. */
  [[nodiscard]] std::vector<std::string> errors() const;

 private:
  /** Hands the outer stop on to the thread's own. */
  struct Forward {
    std::stop_source source;
    void operator()() const { source.request_stop(); }
  };

  void run(const std::stop_token& stop);

  std::string name_;
  IterationFn body_;
  mutable std::mutex mutex_;
  std::map<std::string, std::string> status_;
  std::vector<std::string> errors_;
  std::jthread thread_;
  std::optional<std::stop_callback<Forward>> outer_;
};

}  // namespace codeindex

#endif  // CODEINDEX_MANAGEDTHREAD_H
