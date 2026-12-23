// SPDX-License-Identifier: BSD-3-Clause

#include <owl/async/registry.h>
#include <owl/async/thread.h>
#include <owl/async/watchdog.h>

#include <QObject>
#include <QTest>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <thread>
#include <utility>

#include "loopbeat.h"

// Another thread's loop asked now and then (src/core/loopbeat.h), a queue
// here in Android's main thread's place.
using owl::core::LoopBeat;
using namespace std::chrono_literals;

namespace {

/** A thread that runs what is posted to it, in order. */
class Loop {
 public:
  static void post(std::function<void()> call) {
    {
      const std::scoped_lock lock(mutex);
      ++posted;
      calls.push_back(std::move(call));
    }
    wake.notify_all();
  }

  static inline std::atomic<int> posted = 0;

 private:
  static void run(const std::stop_token& stop) {
    std::unique_lock lock(mutex);
    while (wake.wait(lock, stop, [] { return !calls.empty(); })) {
      const std::function<void()> call = std::move(calls.front());
      calls.pop_front();
      lock.unlock();
      call();
      lock.lock();
    }
  }

  static inline std::mutex mutex;
  static inline std::condition_variable_any wake;
  static inline std::deque<std::function<void()>> calls;
  // Not owl::async's thread: Android's main one isn't either.
  std::jthread thread_{[](const std::stop_token& stop) { run(stop); }};
};

/** Counts the loop's stalls. */
struct Heard {
  std::atomic<int> stalls = 0;
  void hear(const owl::async::Report& report) {
    if (report.thread.name == "loop" &&
        report.what == owl::async::Report::What::kStalled) {
      ++stalls;
    }
  }
};

std::optional<owl::async::ThreadInfo> loopInfo() {
  for (const owl::async::ThreadInfo& thread : owl::async::threads()) {
    if (thread.name == "loop") return thread;
  }
  return std::nullopt;
}

}  // namespace

class TestLoopBeat : public QObject {
  Q_OBJECT

 private slots:
  void init() { Loop::posted = 0; }

  void theLoopIsCountedWhileItIsWatched() {
    const Loop loop;
    auto beat = std::make_unique<LoopBeat>("loop", &Loop::post, 1s, 20ms);
    QVERIFY(!loopInfo());  // Off: nothing sent.
    QCOMPARE(Loop::posted.load(), 0);
    beat->setOn(true);
    QTRY_VERIFY(loopInfo());
    QTRY_VERIFY(Loop::posted > 3);
    QTRY_VERIFY(!loopInfo()->busy);  // It answers: nothing to do.
    beat.reset();
    QTRY_VERIFY(!loopInfo());
  }

  void aLoopThatDoesNotAnswerIsAStall() {
    const Loop loop;
    LoopBeat beat("loop", &Loop::post, 50ms, 20ms);
    beat.setOn(true);
    QTRY_VERIFY(loopInfo());
    Heard heard;
    const owl::async::Watchdog dog(
        owl::async::Watchdog::Listener::bind<&Heard::hear>(heard), 10ms);
    QTest::qWait(400);
    QCOMPARE(heard.stalls.load(), 0);
    Loop::post([] { std::this_thread::sleep_for(800ms); });
    const int before = Loop::posted;
    QTRY_COMPARE(heard.stalls.load(), 1);
    // One message waits for the answer; no more pile up behind it.
    QVERIFY(Loop::posted <= before + 1);
    QTRY_VERIFY(!loopInfo()->busy);
    QTRY_VERIFY(Loop::posted > before + 3);  // And it goes on.
  }

  // The app left the screen: what is sent there waits for its return, which
  // is no stall.
  void offAnUnansweredOneDoesNotCount() {
    const Loop loop;
    LoopBeat beat("loop", &Loop::post, 1s, 20ms);
    beat.setOn(true);
    QTRY_VERIFY(loopInfo());
    Loop::post([] { std::this_thread::sleep_for(300ms); });
    QTRY_VERIFY(loopInfo()->busy);
    beat.setOn(false);
    QVERIFY(!loopInfo()->busy);
    const int sent = Loop::posted;
    QTest::qWait(400);
    QCOMPARE(Loop::posted.load(), sent);
    beat.setOn(true);
    QTRY_VERIFY(Loop::posted > sent + 2);
  }

  void theLoopMayAnswerAfterItIsGone() {
    const Loop loop;
    auto beat = std::make_unique<LoopBeat>("loop", &Loop::post, 1s, 20ms);
    beat->setOn(true);
    QTRY_VERIFY(loopInfo());
    Loop::post([] { std::this_thread::sleep_for(200ms); });
    QTRY_VERIFY(loopInfo()->busy);
    beat.reset();
    QTRY_VERIFY(!loopInfo());
  }
};

QTEST_GUILESS_MAIN(TestLoopBeat)
#include "tst_loopbeat.moc"
