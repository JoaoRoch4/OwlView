// SPDX-License-Identifier: BSD-3-Clause

#include "managedthread.h"

#include <pthread.h>

#include <exception>
#include <utility>

namespace codeindex {
namespace {

/** The system keeps 15 characters of a thread's name, and the NUL. */
constexpr std::size_t kNameLimit = 15;

}  // namespace

ManagedThread::ManagedThread(Config config, IterationFn body,
                             std::stop_token outer)
    : name_(std::move(config.name).substr(0, kNameLimit)),
      body_(std::move(body)),
      thread_([this](const std::stop_token& stop) { run(stop); }) {
  if (outer.stop_possible()) {
    // Runs at once when outer is already stopped.
    outer_.emplace(std::move(outer), Forward{thread_.get_stop_source()});
  }
}

ManagedThread::~ManagedThread() {
  outer_.reset();
  request_stop();
  if (thread_.joinable()) thread_.join();
}

void ManagedThread::request_stop() { thread_.request_stop(); }

bool ManagedThread::joinable() const { return thread_.joinable(); }

const std::string& ManagedThread::name() const { return name_; }

void ManagedThread::set_status(std::string key, std::string value) {
  const std::scoped_lock lock(mutex_);
  status_.insert_or_assign(std::move(key), std::move(value));
}

std::map<std::string, std::string> ManagedThread::status() const {
  const std::scoped_lock lock(mutex_);
  return status_;
}

std::vector<std::string> ManagedThread::errors() const {
  const std::scoped_lock lock(mutex_);
  return errors_;
}

void ManagedThread::run(const std::stop_token& stop) {
  pthread_setname_np(pthread_self(), name_.c_str());
  while (!stop.stop_requested()) {
    std::string error;
    try {
      body_(stop, *this);
    } catch (const std::exception& e) {
      error = name_ + ": " + e.what();
    } catch (...) {
      error = name_ + ": an exception that isn't a std::exception";
    }
    if (!error.empty()) {
      const std::scoped_lock lock(mutex_);
      errors_.push_back(std::move(error));
    }
  }
}

}  // namespace codeindex
