// SPDX-License-Identifier: BSD-3-Clause
// owl::async's locks, waits and results (owl-stl): each test runs the same
// lines for std::jthread and for QThread, which is what the templates promise.
#include <owl/async/latch.h>
#include <owl/async/registry.h>
#include <owl/async/thread.h>
#include <owl/async/threadsafety.h>
#include <owl/external/qt/async/atomic.h>
#include <owl/external/qt/async/condition_variable.h>
#include <owl/external/qt/async/future.h>
#include <owl/external/qt/async/mutex.h>
#include <owl/external/qt/async/semaphore.h>
#include <owl/external/qt/async/shared_mutex.h>
#include <owl/external/qt/async/thread.h>

#include <QTest>
#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace a = owl::async;
using std::chrono::milliseconds;
using Clock = std::chrono::steady_clock;

namespace {

/** A running thread of kind T; the destructor asks it to die and waits. */
template <typename T, typename Body>
auto started(Body body) {
  if constexpr (std::is_same_v<T, QThread>) {
    auto thread = a::thread<QThread>::create("sync", std::move(body));
    thread->start();
    return thread;
  } else {
    return std::make_unique<a::thread<std::jthread>>(
        a::thread<std::jthread>::create("sync", std::move(body)));
  }
}

/** Threads thread of kind T, all running body, until each ended. */
template <typename T, typename Body>
void together(int threads, const Body& body) {
  // Each ends by itself: the latch waits, so no destructor asks it to die.
  a::latch<T> ended(threads);
  std::vector<decltype(started<T>(std::function<void()>()))> all;
  for (int i = 0; i < threads; ++i) {
    all.push_back(started<T>(std::function<void()>([&body, &ended] {
      body();
      ended.count_down();
    })));
  }
  ended.wait();
}

/** A queue as the app's workers have, over T's lock and wait. */
template <typename T>
struct Queue {
  a::mutex<T> mutex{"queue"};
  a::condition_variable<T> wake;
  int items OWL_GUARDED_BY(mutex) = 0;

  void push() {
    {
      const a::lock held(mutex);
      ++items;
    }
    wake.notify_one();
  }
  /** False once the thread is asked to die. */
  bool pop() {
    const a::lock held(mutex);
    if (!wake.wait(mutex, a::this_stop_token(),
                   [this]() OWL_REQUIRES(mutex) { return items > 0; })) {
      return false;
    }
    --items;
    return true;
  }
};

template <typename T>
void everyItemIsTakenOnce() {
  constexpr int kItems = 2000;
  Queue<T> queue;
  a::atomic<T, int> taken;
  a::latch<T> all(kItems);
  const auto take = [&] {
    while (queue.pop()) {
      ++taken;
      all.count_down();
    }
  };
  const auto one = started<T>(take);
  const auto two = started<T>(take);
  for (int i = 0; i < kItems; ++i) queue.push();
  all.wait();
  QCOMPARE(taken.load(), kItems);
  // The two sleep now, and the destructors must wake them.
}

template <typename T>
void aSleeperDies() {
  // Again and again: the ask lands before, during and after the falling
  // asleep.
  Queue<T> queue;
  for (int i = 0; i < 300; ++i) {
    const auto sleeper = started<T>([&queue] { queue.pop(); });
    if (i % 3 == 0) std::this_thread::sleep_for(milliseconds(1));
    sleeper->ask_to_die();
  }
}

template <typename T>
void aTimedWaitGivesUp() {
  a::mutex<T> mutex;
  a::condition_variable<T> wake;
  const a::lock held(mutex);
  const auto began = Clock::now();
  QVERIFY(!wake.wait_for(mutex, milliseconds(30), [] { return false; }));
  QVERIFY(Clock::now() - began >= milliseconds(29));
  QVERIFY(wake.wait_for(mutex, milliseconds(0), [] { return true; }));
}

template <typename T>
void readersReadTogether() {
  a::shared_mutex<T> mutex("cache");
  // Both hold it at the barrier: a lock for one alone would never get there.
  a::barrier<T> both(2);
  together<T>(2, [&] {
    const a::shared_lock held(mutex);
    both.arrive_and_wait();
  });
  {
    const a::shared_lock held(mutex);
    bool wrote = false;
    together<T>(1, [&] {
      if (!mutex.try_lock()) return;
      wrote = true;
      mutex.unlock();
    });
    QVERIFY(!wrote);
  }
  const a::lock held(mutex);
  bool read = false;
  together<T>(1, [&] {
    if (!mutex.try_lock_shared()) return;
    read = true;
    mutex.unlock_shared();
  });
  QVERIFY(!read);
}

/** Whether T's thread waiting for lock, held here, is said by the registry. */
template <typename T, typename Wait, typename Free>
void theWaitIsSaid(Wait wait, Free free, const char* what) {
  const auto waiter = started<T>(wait);
  const auto said = [what] {
    return std::ranges::any_of(a::threads(), [what](const a::ThreadInfo& one) {
      return one.busy && one.what == what;
    });
  };
  const bool seen = QTest::qWaitFor(said, 5000);
  free();
  QVERIFY(seen);
}

template <typename T>
void everyLockSaysItsName() OWL_NO_THREAD_SAFETY_ANALYSIS {
  a::shared_mutex<T> shared("cache");
  shared.lock();
  theWaitIsSaid<T>([&] { const a::shared_lock held(shared); },
                   [&]() OWL_NO_THREAD_SAFETY_ANALYSIS { shared.unlock(); },
                   "waiting for cache");
  a::recursive_mutex<T> again("tree");
  again.lock();
  again.lock();
  again.unlock();
  theWaitIsSaid<T>([&] { const a::lock held(again); },
                   [&]() OWL_NO_THREAD_SAFETY_ANALYSIS { again.unlock(); },
                   "waiting for tree");
  a::timed_mutex<T> timed("disk");
  timed.lock();
  bool got = false;
  together<T>(1, [&] {
    if (!timed.try_lock_for(milliseconds(20))) return;
    got = true;
    timed.unlock();
  });
  QVERIFY(!got);
  theWaitIsSaid<T>([&] { const a::lock held(timed); },
                   [&]() OWL_NO_THREAD_SAFETY_ANALYSIS { timed.unlock(); },
                   "waiting for disk");
}

template <typename T>
void twoPlacesHoldTwo() {
  a::semaphore<T> places(2);
  a::atomic<T, int> inside;
  a::atomic<T, int> most;
  together<T>(6, [&] {
    for (int i = 0; i < 20; ++i) {
      const a::place mine(places);
      const int now = ++inside;
      int before = most.load();
      while (before < now && !most.compare_exchange_strong(before, now)) {
      }
      std::this_thread::sleep_for(std::chrono::microseconds(200));
      --inside;
    }
  });
  QCOMPARE(most.load(), 2);
  QVERIFY(places.try_acquire());
  QVERIFY(places.try_acquire());
  QVERIFY(!places.try_acquire());
  QVERIFY(!places.try_acquire_for(milliseconds(10)));
  places.release(2);
  QVERIFY(places.try_acquire_for(milliseconds(10)));
  places.release();
}

template <typename T>
void aPromiseIsKept() {
  // Move only: the result is handed over, never copied.
  a::promise<T, std::unique_ptr<int>> promise;
  auto future = promise.get_future();
  QVERIFY(future.valid());
  QVERIFY(!future.ready());
  const auto worker = started<T>([promise = std::move(promise)]() mutable {
    promise.set_value(std::make_unique<int>(42));
    promise.set_value(std::make_unique<int>(7));  // Ignored.
  });
  std::optional<std::unique_ptr<int>> got = future.get();
  QVERIFY(got.has_value());
  QCOMPARE(**got, 42);
  QVERIFY(!future.valid());
}

template <typename T>
void aBrokenPromiseGivesNothing() {
  a::future<T, int> future;
  QVERIFY(!future.valid());
  {
    a::promise<T, int> promise;
    future = promise.get_future();
    QVERIFY(!future.ready());
  }
  QVERIFY(future.ready());
  QVERIFY(!future.get().has_value());
}

template <typename T>
void onceIsOnce() {
  a::once_flag<T> flag;
  a::atomic<T, int> ran;
  together<T>(8, [&] { a::call_once(flag, [&] { ++ran; }); });
  QCOMPARE(ran.load(), 1);
}

template <typename T>
void anAskCutsASleepShort() {
  a::latch<T> asleep(1);
  bool whole = true;
  const auto began = Clock::now();
  {
    const auto sleeper = started<T>([&] {
      asleep.count_down();
      whole = a::sleep_for(milliseconds(60'000));
    });
    asleep.wait();
  }
  QVERIFY(!whole);
  QVERIFY(Clock::now() - began < milliseconds(30'000));
  QVERIFY(a::sleep_for(milliseconds(1)));  // Nobody can ask this thread.
}

}  // namespace

class TestOwlSync : public QObject {
  Q_OBJECT

 private slots:
  void aQueueLosesNothing() {
    everyItemIsTakenOnce<std::jthread>();
    everyItemIsTakenOnce<QThread>();
  }
  void aThreadAsleepDiesWhenAsked() {
    aSleeperDies<std::jthread>();
    aSleeperDies<QThread>();
  }
  void aWaitWithATimeGivesUp() {
    aTimedWaitGivesUp<std::jthread>();
    aTimedWaitGivesUp<QThread>();
  }
  void readersShareAndAWriterIsAlone() {
    readersReadTogether<std::jthread>();
    readersReadTogether<QThread>();
  }
  void aWaitForAnyLockIsSaidByName() {
    everyLockSaysItsName<std::jthread>();
    everyLockSaysItsName<QThread>();
  }
  void aSemaphoreHasItsPlaces() {
    twoPlacesHoldTwo<std::jthread>();
    twoPlacesHoldTwo<QThread>();
  }
  void aResultComesFromAnotherThread() {
    aPromiseIsKept<std::jthread>();
    aPromiseIsKept<QThread>();
  }
  void aPromiseThatDiedGivesNothing() {
    aBrokenPromiseGivesNothing<std::jthread>();
    aBrokenPromiseGivesNothing<QThread>();
  }
  void aFutureIsQtsToo() {
    a::promise<QThread, int> promise;
    const auto future = promise.get_future();
    int got = 0;
    future.qt().then(this, [&got](int value) { got = value; });
    const auto worker = started<QThread>(
        [promise = std::move(promise)]() mutable { promise.set_value(5); });
    QTRY_COMPARE(got, 5);
  }
  void aCallOnceRunsOnce() {
    onceIsOnce<std::jthread>();
    onceIsOnce<QThread>();
  }
  void aSleepEndsWhenAskedToDie() {
    anAskCutsASleepShort<std::jthread>();
    anAskCutsASleepShort<QThread>();
  }
};

QTEST_GUILESS_MAIN(TestOwlSync)
#include "tst_owlsync.moc"
