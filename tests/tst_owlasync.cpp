// SPDX-License-Identifier: BSD-3-Clause
// owl::async (owl-stl's include/owl/async) and its Qt side
// (include/owl/external/qt/async): work that must not run on the GUI thread
// (the user, 2026-12-14: "Ja cria o owl::async", after the review of what
// blocks the main and UI threads). A Worker is one thread, started by the
// first task, that runs its tasks in order; a Task holds what it calls
// inline, never on the heap.
#include <owl/async/errand.h>
#include <owl/async/task.h>
#include <owl/async/worker.h>
#include <owl/external/qt/async/async.h>

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QSignalSpy>
#include <QTest>
#include <QThread>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace {

using owl::async::Errand;
using owl::async::Posted;
using owl::async::Task;
using owl::async::Worker;

/** Counts its copies alive, to see when a task frees what it holds. */
struct Alive {
  static inline std::atomic<int> count = 0;
  Alive() { ++count; }
  Alive(const Alive&) { ++count; }
  Alive(Alive&&) noexcept { ++count; }
  Alive& operator=(const Alive&) = default;
  Alive& operator=(Alive&&) noexcept = default;
  ~Alive() { --count; }
};

}  // namespace

class TestOwlAsync : public QObject {
  Q_OBJECT

 private slots:
  void aTaskCallsWhatItHolds() {
    int calls = 0;
    Task task([&calls] { ++calls; });
    QVERIFY(static_cast<bool>(task));
    task();
    QCOMPARE(calls, 1);
  }

  void aTaskHoldsAMoveOnlyCapture() {
    auto value = std::make_unique<int>(7);
    int seen = 0;
    Task task([value = std::move(value), &seen] { seen = *value; });
    Task moved = std::move(task);
    QVERIFY(!static_cast<bool>(task));
    moved();
    QCOMPARE(seen, 7);
  }

  void aTaskFreesItsCaptureWhenDestroyed() {
    Alive::count = 0;
    {
      Task task([held = Alive()] { static_cast<void>(held); });
      QCOMPARE(Alive::count.load(), 1);
      Task other = std::move(task);
      QCOMPARE(Alive::count.load(), 1);
    }
    QCOMPARE(Alive::count.load(), 0);
  }

  void noThreadUntilTheFirstTask() {
    Worker worker;
    QVERIFY(!worker.running());
    worker.post([] {});
    QVERIFY(worker.running());
  }

  // A worker's thread ends by itself once it has served its queue and
  // waited its linger with nothing to do (the user, 2026-12-15: "adiciona
  // raii nas threads assim elas deletam depois de servir"); the next task
  // starts another.
  void anIdleWorkerEndsItsThread() {
    Worker worker(std::chrono::milliseconds(20));
    std::atomic<int> calls = 0;
    worker.post([&calls] { ++calls; });
    worker.flush();
    QTRY_VERIFY(!worker.running());
    QCOMPARE(worker.post([&calls] { ++calls; }), Posted::kQueued);
    QVERIFY(worker.running());
    worker.flush();
    QCOMPARE(calls.load(), 2);
  }

  // Worker::kKeep: the thread stays until stop(), as before.
  void aKeptWorkerKeepsItsThread() {
    Worker worker(Worker::kKeep);
    worker.post([] {});
    worker.flush();
    QTest::qWait(100);
    QVERIFY(worker.running());
  }

  // Tasks posted while the idle thread ends are never lost: each runs once,
  // in order.
  void tasksPostedAsItEndsStillRun() {
    Worker worker(std::chrono::milliseconds(0));
    QList<int> order;
    std::mutex order_mutex;
    for (int i = 0; i < 2000; ++i) {
      worker.post([&order, &order_mutex, i] {
        const std::scoped_lock lock(order_mutex);
        order.append(i);
      });
      if (i % 7 == 0) std::this_thread::yield();
    }
    worker.flush();
    const std::scoped_lock lock(order_mutex);
    QCOMPARE(order.size(), 2000);
    for (int i = 0; i < 2000; ++i) QCOMPARE(order.at(i), i);
  }

  void tasksRunInOrderOffTheCallersThread() {
    Worker worker;
    QList<int> order;
    std::thread::id where;
    for (int i = 0; i < 100; ++i) {
      QCOMPARE(worker.post([&order, &where, i] {
        order.append(i);
        where = std::this_thread::get_id();
      }),
               Posted::kQueued);
    }
    worker.flush();
    QCOMPARE(order.size(), 100);
    for (int i = 0; i < 100; ++i) QCOMPARE(order.at(i), i);
    QVERIFY(where != std::this_thread::get_id());
  }

  void flushWaitsForWhatIsQueued() {
    Worker worker;
    std::atomic<bool> done = false;
    worker.post([&done] {
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      done = true;
    });
    worker.flush();
    QVERIFY(done.load());
  }

  void flushOnTheWorkerReturnsAtOnce() {
    Worker worker;
    std::atomic<bool> after = false;
    worker.post([&worker, &after] {
      worker.flush();  // Would wait for itself.
      after = true;
    });
    worker.flush();
    QVERIFY(after.load());
  }

  void aTaskPostedFromATaskRuns() {
    Worker worker;
    std::atomic<int> calls = 0;
    worker.post([&worker, &calls] {
      ++calls;
      worker.post([&calls] { ++calls; });
    });
    QTRY_COMPARE(calls.load(), 2);
  }

  void stopRunsWhatIsQueuedAndEndsTheThread() {
    Worker worker;
    std::atomic<int> calls = 0;
    for (int i = 0; i < 10; ++i) {
      worker.post([&calls] {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        ++calls;
      });
    }
    worker.stop();
    QCOMPARE(calls.load(), 10);
    QVERIFY(!worker.running());
    worker.post([&calls] { ++calls; });
    QVERIFY(worker.running());
    worker.flush();
    QCOMPARE(calls.load(), 11);
  }

  void stopFromATaskDoesNotWaitForItself() {
    Worker worker;
    std::atomic<bool> after = false;
    worker.post([&worker, &after] {
      worker.stop();  // Would join its own thread.
      after = true;
    });
    QTRY_VERIFY(after.load());
    worker.stop();
    QVERIFY(!worker.running());
  }

  void afterCloseATaskRunsInPlace() {
    Worker worker;
    worker.close();
    std::thread::id where;
    QCOMPARE(worker.post([&where] { where = std::this_thread::get_id(); }),
             Posted::kRanHere);
    QCOMPARE(where, std::this_thread::get_id());
    QVERIFY(!worker.running());
  }

  void theWorkerFreesATasksCaptureOnItsThread() {
    Alive::count = 0;
    Worker worker;
    worker.post([held = Alive()] { static_cast<void>(held); });
    worker.flush();
    QCOMPARE(Alive::count.load(), 0);
  }

  void theResultArrivesOnTheContextsThread() {
    Worker worker;
    QObject context;
    std::thread::id workedOn;
    QThread* doneOn = nullptr;
    int result = 0;
    owl::external::qt::async::run(
        worker, &context,
        [&workedOn] {
          workedOn = std::this_thread::get_id();
          return 42;
        },
        [&result, &doneOn](int value) {
          result = value;
          doneOn = QThread::currentThread();
        });
    QTRY_COMPARE(result, 42);
    QCOMPARE(doneOn, context.thread());
    QVERIFY(workedOn != std::this_thread::get_id());
  }

  void aVoidWorkStillCallsDone() {
    Worker worker;
    QObject context;
    bool done = false;
    owl::external::qt::async::run(
        worker, &context, [] {}, [&done] { done = true; });
    QTRY_VERIFY(done);
  }

  void aMoveOnlyResultArrives() {
    Worker worker;
    QObject context;
    int seen = 0;
    owl::external::qt::async::run(
        worker, &context, [] { return std::make_unique<int>(9); },
        [&seen](std::unique_ptr<int> value) { seen = *value; });
    QTRY_COMPARE(seen, 9);
  }

  void aDeletedContextGetsNothing() {
    Worker worker;
    bool done = false;
    {
      QObject context;
      owl::external::qt::async::run(
          worker, &context, [] { return 1; }, [&done](int) { done = true; });
      worker.flush();  // The result is posted to the context, not yet run.
    }
    QTest::qWait(20);
    QVERIFY(!done);
  }

  // An Errand (the user, 2026-12-23: "cria uma thread bem rapidinho e já
  // deleta, que é para ela atender essas chamadas de JNI").
  void anErrandsThreadGoesOnceItHasServed() {
    Errand errand("errand");
    QVERIFY(!errand.running());
    std::atomic<std::thread::id> served;
    errand.send([&served] { served = std::this_thread::get_id(); });
    QTRY_VERIFY(!errand.running());  // By itself, nobody asked it to end.
    QVERIFY(served.load() != std::thread::id());
    QVERIFY(served.load() != std::this_thread::get_id());
    // The next one has another thread, which works as the first.
    std::atomic<int> calls = 0;
    errand.send([&calls] { ++calls; });
    QTRY_COMPARE(calls.load(), 1);
    QTRY_VERIFY(!errand.running());
  }

  void whoSendsAnErrandNeverWaits() {
    std::atomic<bool> let = false;
    Errand errand("errand");
    QElapsedTimer clock;
    clock.start();
    errand.send([&let] {
      while (!let) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    });
    errand.send([] {});
    QVERIFY(clock.elapsed() < 1000);
    QVERIFY(errand.running());
    let = true;
  }

  void anErrandKeepsTheOrder() {
    std::vector<int> seen;
    {
      Errand errand("errand");
      for (int i = 0; i < 200; ++i) {
        errand.send([&seen, i] { seen.push_back(i); });
        // Some find the thread at work, some gone, some leaving.
        if (i % 3 == 0) std::this_thread::yield();
        if (i % 50 == 0) errand.flush();
      }
    }  // The end waits for them all.
    QCOMPARE(seen.size(), std::size_t{200});
    QVERIFY(std::ranges::is_sorted(seen));
  }

  void anErrandsAnswerArrivesOnTheContextsThread() {
    Errand errand("errand");
    QObject context;
    QThread* answered = nullptr;
    int answer = 0;
    owl::external::qt::async::run(
        errand, &context, [] { return 42; },
        [&answer, &answered](int value) {
          answer = value;
          answered = QThread::currentThread();
        });
    QCOMPARE(answer, 0);  // Never before the loop turns.
    QTRY_COMPARE(answer, 42);
    QCOMPARE(answered, context.thread());
  }
};

QTEST_GUILESS_MAIN(TestOwlAsync)
#include "tst_owlasync.moc"
