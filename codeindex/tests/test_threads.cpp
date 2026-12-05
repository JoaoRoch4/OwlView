// SPDX-License-Identifier: BSD-3-Clause

#include <array>
#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "managedthread.h"
#include "memorybudget.h"
#include "memorymanagement.h"

namespace {

using namespace std::chrono_literals;
using codeindex::ManagedThread;
using codeindex::MemoryManagement;

/** Whether done() turned true within 5 s. */
bool waitUntil(const std::function<bool()>& done) {
  const auto until = std::chrono::steady_clock::now() + 5s;
  while (!done()) {
    if (std::chrono::steady_clock::now() > until) return false;
    std::this_thread::sleep_for(1ms);
  }
  return true;
}

/** How long destroying the thread took: a hung join fails the test. */
std::chrono::steady_clock::duration destroy(
    std::optional<ManagedThread>& thread) {
  const auto start = std::chrono::steady_clock::now();
  thread.reset();
  return std::chrono::steady_clock::now() - start;
}

TEST_CASE("runs until stopped", "[threads]") {
  std::atomic<int> count{0};
  std::optional<ManagedThread> thread;
  thread.emplace(ManagedThread::Config{"count"},
                 [&](const std::stop_token&, ManagedThread&) {
                   ++count;
                   std::this_thread::sleep_for(1ms);
                 });
  REQUIRE(waitUntil([&] { return count >= 3; }));
  CHECK(destroy(thread) < 1s);
}

TEST_CASE("one-shot stops itself", "[threads]") {
  std::atomic<int> count{0};
  std::optional<ManagedThread> thread;
  thread.emplace(ManagedThread::Config{"once"},
                 [&](const std::stop_token&, ManagedThread& self) {
                   self.set_status("state", "done");
                   ++count;
                   self.request_stop();
                 });
  REQUIRE(waitUntil([&] { return count >= 1; }));
  std::this_thread::sleep_for(20ms);  // Room for a second iteration.
  CHECK(thread->status().at("state") == "done");
  CHECK(destroy(thread) < 1s);
  CHECK(count == 1);
}

TEST_CASE("a throw keeps the thread", "[threads]") {
  std::atomic<int> count{0};
  std::optional<ManagedThread> thread;
  thread.emplace(ManagedThread::Config{"t"},
                 [&](const std::stop_token&, ManagedThread&) {
                   if (++count == 1) throw std::runtime_error("boom");
                   std::this_thread::sleep_for(1ms);
                 });
  REQUIRE(waitUntil([&] { return count >= 2; }));
  CHECK(thread->errors() == std::vector<std::string>{"t: boom"});
  CHECK(destroy(thread) < 1s);
}

TEST_CASE("outer stop stops it", "[threads]") {
  std::stop_source outer;
  std::mutex mutex;
  std::condition_variable_any wake;
  std::atomic<bool> woke{false};
  std::optional<ManagedThread> thread;
  thread.emplace(
      ManagedThread::Config{"outer"},
      [&](const std::stop_token& stop, ManagedThread&) {
        std::unique_lock lock(mutex);
        wake.wait(lock, stop, [] { return false; });
        woke = true;
      },
      outer.get_token());
  std::this_thread::sleep_for(20ms);
  outer.request_stop();
  CHECK(waitUntil([&] { return woke.load(); }));
  CHECK(destroy(thread) < 1s);
}

TEST_CASE("a wait wakes on stop", "[threads]") {
  std::mutex mutex;
  std::condition_variable_any wake;
  std::atomic<bool> woke{false};
  std::optional<ManagedThread> thread;
  thread.emplace(ManagedThread::Config{"wait"},
                 [&](const std::stop_token& stop, ManagedThread&) {
                   std::unique_lock lock(mutex);
                   wake.wait(lock, stop, [] { return false; });
                   woke = true;
                 });
  std::this_thread::sleep_for(20ms);
  thread->request_stop();
  CHECK(waitUntil([&] { return woke.load(); }));
  CHECK(destroy(thread) < 1s);
}

TEST_CASE("name is cut to 15", "[threads]") {
  const ManagedThread thread(
      ManagedThread::Config{"abcdefghijklmnopqrstu"},
      [](const std::stop_token&, ManagedThread& self) { self.request_stop(); });
  CHECK(thread.name() == "abcdefghijklmno");
}

/** Notes its destruction in a log the test keeps. */
struct Noted {
  Noted(std::vector<std::string>& log, std::string name)
      : log_(log), name_(std::move(name)) {}
  Noted(const Noted&) = delete;
  Noted& operator=(const Noted&) = delete;
  ~Noted() { log_.push_back(name_); }

  std::vector<std::string>& log_;
  std::string name_;
};
struct A : Noted {
  using Noted::Noted;
};
struct B : Noted {
  using Noted::Noted;
};

TEST_CASE("Push twice is one object", "[threads]") {
  MemoryManagement memory;
  std::vector<std::string> log;
  A& first = memory.Push<A>("a", log, "first");
  A& second = memory.Push<A>("a again", log, "second");
  CHECK(&first == &second);
  CHECK(first.name_ == "first");
  CHECK(memory.objectCount() == 1);
  CHECK(log.empty());  // The second was never built.
}

TEST_CASE("Adopt refuses a type it has", "[threads]") {
  MemoryManagement memory;
  std::vector<std::string> log;
  A& kept = memory.Adopt<A>("a", std::make_unique<A>(log, "kept"));
  A& again = memory.Adopt<A>("a", std::make_unique<A>(log, "dropped"));
  CHECK(&kept == &again);
  CHECK(log == std::vector<std::string>{"dropped"});
  CHECK(memory.Get<A>() == &kept);
}

TEST_CASE("ReleaseAll is LIFO", "[threads]") {
  std::vector<std::string> log;
  {
    MemoryManagement memory;
    memory.Push<A>("a", log, "A");
    memory.Push<B>("b", log, "B");
    memory.ReleaseAll();
    CHECK(log == std::vector<std::string>{"B", "A"});
    CHECK(memory.objectCount() == 0);
  }
  CHECK(log.size() == 2);  // The destructor found nothing left.
}

TEST_CASE("Release destroys now", "[threads]") {
  MemoryManagement memory;
  std::vector<std::string> log;
  memory.Push<A>("a", log, "A");
  memory.Push<B>("b", log, "B");
  memory.Release<A>();
  CHECK(log == std::vector<std::string>{"A"});
  CHECK(memory.Get<A>() == nullptr);
  CHECK(memory.Get<B>() != nullptr);
  CHECK(memory.objectCount() == 1);
}

TEST_CASE("totalBytes sums sizeof", "[threads]") {
  MemoryManagement memory;
  memory.Push<std::array<char, 16>>("sixteen");
  memory.Push<std::array<char, 48>>("forty-eight");
  CHECK(memory.totalBytes() == 64);
}

TEST_CASE("readers for the memory", "[threads]") {
  CHECK(codeindex::readersFor(2, 4 << 20) == 2);
  CHECK(codeindex::readersFor(3, 1 << 20) == 1);
  CHECK(codeindex::readersFor(5, 8 << 20) == 3);
  CHECK(codeindex::readersFor(2, -1) == 2);
  CHECK(codeindex::readersFor(0, 100) == 1);
  CHECK_FALSE(codeindex::roomForAnother(std::int64_t{300} * 1024));
  CHECK(codeindex::roomForAnother(std::int64_t{400} * 1024));
  CHECK(codeindex::roomForAnother(-1));
}

}  // namespace
