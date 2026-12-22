// SPDX-License-Identifier: BSD-3-Clause
// owl-stl's named threads, locks and their watchdog (the user, 2026-12-22:
// "um watchdog de thread seria interessante", "todas são contadas pelo
// watchdog, mas o tipo muda"): owl::async::thread<std::jthread> and
// <QThread>, mutex<T>, owl::async's registry and Watchdog, and the Qt pool
// and event loop in it.
#include <owl/async/atomic.h>
#include <owl/async/mutex.h>
#include <owl/async/registry.h>
#include <owl/async/thread.h>
#include <owl/async/watchdog.h>
#include <owl/async/worker.h>
#include <owl/external/qt/async/atomic.h>
#include <owl/external/qt/async/mutex.h>
#include <owl/external/qt/async/thread.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QObject>
#include <QTest>
#include <QThread>
#include <QThreadPool>
#include <QTimer>
#include <QWaitCondition>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using namespace std::chrono_literals;
using owl::async::Busy;
using owl::async::Kind;
using owl::async::Report;
using owl::async::ThreadInfo;
using owl::async::Watchdog;
using JThread = owl::async::thread<std::jthread>;
using QtThread = owl::async::thread<QThread>;

namespace {

/** The registered thread of that name, if any. */
std::optional<ThreadInfo> named(std::string_view name) {
  for (ThreadInfo& info : owl::async::threads()) {
    if (info.name == name) return std::move(info);
  }
  return std::nullopt;
}

/** What a watchdog said. */
struct Heard {
  std::mutex mutex;
  std::vector<Report> reports;
  void hear(const Report& report) {
    const std::scoped_lock lock(mutex);
    reports.push_back(report);
  }
  int count(Report::What what, std::string_view name) {
    const std::scoped_lock lock(mutex);
    return static_cast<int>(
        std::ranges::count_if(reports, [&](const Report& r) {
          return r.what == what && r.thread.name == name;
        }));
  }
  std::string whatOf(std::string_view name) {
    const std::scoped_lock lock(mutex);
    for (const Report& r : reports) {
      if (r.thread.name == name) return r.thread.what;
    }
    return {};
  }
  Watchdog::Listener listener() {
    return Watchdog::Listener::bind<&Heard::hear>(*this);
  }
};

/** A thread<T> running body, whatever T's own way to begin. */
template <typename Body>
auto running(std::type_identity<std::jthread> /*kind*/, Body body) {
  return std::make_unique<owl::async::thread<std::jthread>>(
      owl::async::thread<std::jthread>::create("mortal", std::move(body)));
}
template <typename Body>
auto running(std::type_identity<QThread> /*kind*/, Body body) {
  auto thread = owl::async::thread<QThread>::create("mortal", std::move(body));
  thread->start();
  return thread;
}

/** ask_to_die() and RAII, the same for each T. */
template <typename T>
void checkDeath() {
  using owl::async::threads;
  const std::type_identity<T> kind;
  std::atomic<bool> up = false;
  std::atomic<int> died = 0;
  // Long work that looks, and a wait that the ask itself wakes.
  auto looks = running(kind, [&up, &died] {
    up = true;
    while (!owl::async::asked_to_die()) std::this_thread::sleep_for(1ms);
    ++died;
  });
  QTRY_VERIFY(up);
  looks->ask_to_die();  // Returns at once…
  QTRY_COMPARE(died, 1);
  looks.reset();  // …and the holder's end waits.
  up = false;
  auto waits = running(kind, [&up, &died](const std::stop_token& stop) {
    std::mutex mutex;
    std::condition_variable_any never;
    std::unique_lock lock(mutex);
    up = true;
    never.wait(lock, stop, [] { return false; });
    ++died;
  });
  QTRY_VERIFY(up);
  waits.reset();
  QCOMPARE(died, 2);
  // One that takes its time to die: it shows as asked.
  std::atomic<bool> let = false;
  up = false;
  auto slow = running(kind, [&up, &let] {
    up = true;
    while (!let) std::this_thread::sleep_for(1ms);
  });
  QTRY_VERIFY(up);
  const auto askedOne = [] {
    return std::ranges::any_of(threads(), [](const auto& thread) {
      return thread.name == "mortal" && thread.asked;
    });
  };
  QVERIFY(!askedOne());
  slow->ask_to_die();
  QVERIFY(askedOne());
  let = true;
  slow.reset();
  QVERIFY(std::ranges::none_of(
      threads(), [](const auto& thread) { return thread.name == "mortal"; }));
}

/** Threads of type T counting in one value, then each other kind of it. */
template <typename T>
void checkAtomic() {
  owl::async::atomic<T, int> count;
  QCOMPARE(count.load(), 0);
  {
    std::vector<owl::async::thread<std::jthread>> threads;
    for (int i = 0; i < 4; ++i) {
      threads.push_back(
          owl::async::thread<std::jthread>::create("count", [&count] {
            for (int n = 0; n < 1000; ++n) ++count;
          }));
    }
  }
  QCOMPARE(count.load(), 4000);
  QCOMPARE(count.exchange(7), 4000);
  int expected = 1;
  QVERIFY(!count.compare_exchange_strong(expected, 9));
  QCOMPARE(expected, 7);
  QVERIFY(count.compare_exchange_strong(expected, 9));
  count = 12;
  QCOMPARE(static_cast<int>(count), 12);

  owl::async::atomic<T, bool> on;
  QVERIFY(!on.load());
  QVERIFY(!on.exchange(true));
  QVERIFY(on);
  owl::async::atomic<T, int*> pointer;
  QVERIFY(pointer.load() == nullptr);
  pointer.store(&expected);
  QVERIFY(pointer.load() == &expected);
}

}  // namespace

class TestOwlWatchdog : public QObject {
  Q_OBJECT

 private slots:
  // Each type of thread is counted as its own kind, while it runs only.
  void eachThreadIsCountedAsItsKind() {
    std::atomic<bool> go = false;
    {
      const JThread jthread = JThread::create("a jthread", [&go] {
        while (!go) std::this_thread::sleep_for(1ms);
      });
      const auto qthread = QtThread::create("a qthread", [&go] {
        while (!go) std::this_thread::sleep_for(1ms);
      });
      qthread->start();
      QTRY_VERIFY(named("a jthread") && named("a qthread"));
      QVERIFY(named("a jthread")->kind == Kind::kJThread);
      QVERIFY(named("a qthread")->kind == Kind::kQThread);
      QVERIFY(!named("a jthread")->busy);
      QVERIFY(named("a jthread")->id != named("a qthread")->id);
      go = true;
    }
    QVERIFY(!named("a jthread"));
    QVERIFY(!named("a qthread"));
  }

  // The holder's end stops and joins the thread, of either type.
  void theHolderEndsItsThread() {
    std::atomic<int> ended = 0;
    {
      const JThread jthread =
          JThread::create("stops", [&ended](const std::stop_token& stop) {
            while (!stop.stop_requested()) std::this_thread::sleep_for(1ms);
            ++ended;
          });
      const auto qthread = QtThread::create("stops too", [&ended] {
        while (!QThread::currentThread()->isInterruptionRequested()) {
          std::this_thread::sleep_for(1ms);
        }
        ++ended;
      });
      qthread->start();
      QTRY_VERIFY(qthread->isRunning());
    }
    QCOMPARE(ended.load(), 2);
  }

  // A pool's thread is counted while its task runs, by the task's name.
  void aPoolsTaskIsCountedWhileItRuns() {
    QThreadPool pool;
    std::atomic<bool> go = false;
    owl::external::qt::async::start(pool, "a task", [&go] {
      while (!go) std::this_thread::sleep_for(1ms);
    });
    QTRY_VERIFY(named("a task"));
    QVERIFY(named("a task")->kind == Kind::kPool);
    QVERIFY(named("a task")->busy);
    go = true;
    pool.waitForDone();
    QVERIFY(!named("a task"));
  }

  void aWorkInsideAnotherCoversIt() {
    const JThread thread = JThread::create("nested", [] {
      const Busy outer("outer");
      {
        const Busy inner("inner", 5s);
        QCOMPARE(named("nested")->what, std::string("inner"));
        QVERIFY(named("nested")->limit == 5s);
      }
      QCOMPARE(named("nested")->what, std::string("outer"));
    });
  }

  void aLongNameIsCut() {
    const Busy busy(std::string(500, 'x'));
    bool seen = false;
    for (const ThreadInfo& info : owl::async::threads()) {
      seen = seen || info.what == std::string(64, 'x');
    }
    QVERIFY(seen);
  }

  // Past its limit it is said once; when it moves on, once more.
  void aStallIsSaidOnceAndItsEnd() {
    Heard heard;
    Watchdog dog(heard.listener(), 10ms);
    std::atomic<bool> go = false;
    const JThread thread = JThread::create("stuck", [&go] {
      const Busy busy("a long read", 50ms);
      while (!go) std::this_thread::sleep_for(1ms);
    });
    QTRY_COMPARE(heard.count(Report::What::kStalled, "stuck"), 1);
    QCOMPARE(heard.whatOf("stuck"), std::string("a long read"));
    QTest::qWait(100);
    QCOMPARE(heard.count(Report::What::kStalled, "stuck"), 1);
    QCOMPARE(heard.count(Report::What::kBack, "stuck"), 0);
    go = true;
    QTRY_COMPARE(heard.count(Report::What::kBack, "stuck"), 1);
  }

  // Work that beats, and an idle thread, are never a stall.
  void progressAndRestAreNoStall() {
    Heard heard;
    Watchdog dog(heard.listener(), 10ms);
    const JThread beats =
        JThread::create("beats", [](const std::stop_token& stop) {
          Busy busy("many files", 500ms);
          while (!stop.stop_requested()) {
            std::this_thread::sleep_for(5ms);
            owl::async::heartbeat();
          }
        });
    const JThread rests =
        JThread::create("rests", [](const std::stop_token& stop) {
          {
            const Busy busy("a bit", 50ms);
          }
          while (!stop.stop_requested()) std::this_thread::sleep_for(1ms);
        });
    QTest::qWait(800);
    QCOMPARE(heard.count(Report::What::kStalled, "beats"), 0);
    QCOMPARE(heard.count(Report::What::kStalled, "rests"), 0);
  }

  // It sleeps while all are idle, and the next work wakes it.
  void aRestingWatchdogWakesWithTheNextWork() {
    Heard heard;
    Watchdog dog(heard.listener(), 10ms);
    QTest::qWait(50);  // Nobody busy: it rests.
    std::atomic<bool> go = false;
    const JThread thread = JThread::create("late", [&go] {
      const Busy busy("work", 30ms);
      while (!go) std::this_thread::sleep_for(1ms);
    });
    QTRY_COMPARE(heard.count(Report::What::kStalled, "late"), 1);
    go = true;
  }

  // Stopped at any moment, resting or not, it ends at once.
  void theWatchdogEndsWhenAsked() {
    Heard heard;
    for (int i = 0; i < 200; ++i) {
      Watchdog dog(heard.listener(), 10s);
      if (i % 3 == 0) std::this_thread::yield();
      if (i % 3 == 1) std::this_thread::sleep_for(200us);
    }
  }

  // Both locks: exclusive, and a thread kept waiting says for which.
  void aThreadWaitingForALockIsSaid() {
    owl::async::mutex<std::jthread> std_lock("the list");
    owl::async::mutex<QThread> qt_lock("the queue");
    std::atomic<int> refused = 0;
    JThread one;
    JThread two;
    {
      const owl::async::lock std_held(std_lock);
      const owl::async::lock qt_held(qt_lock);
      one = JThread::create("one", [&std_lock, &refused] {
        if (std_lock.try_lock()) {
          std_lock.unlock();
        } else {
          ++refused;
        }
        const owl::async::lock held(std_lock);
      });
      two = JThread::create("two", [&qt_lock, &refused] {
        if (qt_lock.try_lock()) {
          qt_lock.unlock();
        } else {
          ++refused;
        }
        const owl::async::lock held(qt_lock);
      });
      // Bounded, and never a QTRY_: that returns past the locks' scope.
      const auto waits = [](std::string_view name) {
        const std::optional<ThreadInfo> info = named(name);
        return info && info->busy;
      };
      static_cast<void>(QTest::qWaitFor(
          [&waits] { return waits("one") && waits("two"); }, 5000));
      QCOMPARE(named("one")->what, std::string("waiting for the list"));
      QCOMPARE(named("two")->what, std::string("waiting for the queue"));
    }
    one.join();
    two.join();
    QCOMPARE(refused.load(), 2);
  }

  // mutex<QThread> is a QMutex to Qt's wait condition.
  void aWaitConditionTakesTheQtLock() {
    owl::async::mutex<QThread> lock;
    QWaitCondition wake;
    bool ready = false;
    const JThread thread = JThread::create("sets", [&] {
      const owl::async::lock held(lock);
      ready = true;
      wake.wakeAll();
    });
    const owl::async::lock held(lock);
    while (!ready) QVERIFY(wake.wait(&lock, 5000));
  }

  // A worker's thread carries its name, and its tasks are its work.
  void aWorkersTasksAreItsWork() {
    std::atomic<bool> go = false;
    owl::async::Worker worker("disk");
    static_cast<void>(worker.post([&go] {
      while (!go) std::this_thread::sleep_for(1ms);
    }));
    QTRY_VERIFY(named("disk") && named("disk")->busy);
    go = true;
    worker.flush();
    QTRY_VERIFY(!named("disk") || !named("disk")->busy);
  }

  // The event loop: a slot that blocks it is a stall; waiting for events
  // is not.
  void aBlockedEventLoopIsSaid() {
    Heard heard;
    const owl::external::qt::async::LoopWatch loop("gui", 100ms);
    Watchdog dog(heard.listener(), 10ms);
    QTest::qWait(400);  // At rest, in the loop.
    QCOMPARE(heard.count(Report::What::kStalled, "gui"), 0);
    QTimer::singleShot(0, this, [] { std::this_thread::sleep_for(300ms); });
    QTest::qWait(500);
    QCOMPARE(heard.count(Report::What::kStalled, "gui"), 1);
    QCOMPARE(heard.whatOf("gui"), std::string("events"));
    QTRY_COMPARE(heard.count(Report::What::kBack, "gui"), 1);
  }

  // Qt says the loop will block before it runs a timer or a touch: what
  // stalled there went unseen until owl-stl's 0.25.0 (6.2 s on the phone,
  // 2026-12-22). A loop that really waits, as an app's: qWait() never does.
  void aBlockedTimerIsSaid() {
    Heard heard;
    const owl::external::qt::async::LoopWatch loop("gui", 100ms);
    Watchdog dog(heard.listener(), 10ms);
    QEventLoop events;
    QTimer::singleShot(50ms, &events,
                       [] { std::this_thread::sleep_for(300ms); });
    // At rest for a while after it: that is no second stall.
    QTimer::singleShot(900ms, &events, &QEventLoop::quit);
    events.exec();
    QCOMPARE(heard.count(Report::What::kStalled, "gui"), 1);
    QCOMPARE(heard.whatOf("gui"), std::string("events"));
    QCOMPARE(heard.count(Report::What::kBack, "gui"), 1);
  }

  // owl::async::atomic<T, Value>: one face over the standard's and Qt's.
  void anAtomicIsTheSameForBothThreads() {
    checkAtomic<std::jthread>();
    checkAtomic<QThread>();
  }

  // RAII and ask to die (the user, 2026-12-22), on both kinds.
  void aThreadAskedToDieDies() {
    checkDeath<std::jthread>();
    checkDeath<QThread>();
    QVERIFY(!owl::async::asked_to_die());  // Nobody asks this one.
  }

  // What a debugger shows: name-owl, cut to the system's 15 characters.
  void theSystemsNamesEndInOwl() {
#ifndef Q_OS_LINUX
    QSKIP("The names are read back from /proc.");
#endif
    const auto systemName = [] {
      QFile comm(QStringLiteral("/proc/thread-self/comm"));
      return comm.open(QIODevice::ReadOnly) ? comm.readAll().trimmed()
                                            : QByteArray();
    };
    QByteArray jthread;
    QByteArray qthread;
    QByteArray pooled;
    JThread::create("reduce-decode", [&] { jthread = systemName(); }).join();
    auto thread = QtThread::create("info", [&] { qthread = systemName(); });
    thread->start();
    thread->wait();
    QThreadPool pool;
    owl::external::qt::async::start(pool, "read a list",
                                    [&] { pooled = systemName(); });
    pool.waitForDone();
    QCOMPARE(jthread, QByteArray("reduce-deco-owl"));
    QCOMPARE(qthread, QByteArray("info-owl"));
    QCOMPARE(pooled, QByteArray("read-a-list-owl"));
    // The first thread's is the process's: a Busy here doesn't change it.
    const QByteArray process = systemName();
    const Busy busy("something");
    QCOMPARE(systemName(), process);
  }

  // Who waits for a thread that doesn't die is at "waiting for it".
  void waitingForAThreadToDieIsWork() {
    Heard heard;
    const owl::async::Watchdog dog(heard.listener(), 20ms);
    std::atomic<bool> up = false;
    std::atomic<bool> let = false;
    auto stubborn =
        owl::async::thread<std::jthread>::create("stubborn", [&up, &let] {
          up = true;
          while (!let) std::this_thread::sleep_for(1ms);
        });
    QTRY_VERIFY(up);
    std::atomic<bool> seen = false;
    const auto looker =
        owl::async::thread<std::jthread>::create("looker", [&let, &seen] {
          for (int i = 0; i < 2000 && !seen; ++i) {
            seen = std::ranges::any_of(
                owl::async::threads(), [](const auto& thread) {
                  return thread.what == "waiting for stubborn";
                });
            std::this_thread::sleep_for(1ms);
          }
          let = true;
        });
    stubborn.finish();
    QVERIFY(seen);
  }
};

// QTEST_GUILESS_MAIN's, with the application whose LoopWatch sees every event.
int main(int argc, char* argv[]) {
  const owl::external::qt::async::WatchedApp<QCoreApplication> app(argc, argv);
  TestOwlWatchdog test;
  QTEST_SET_MAIN_SOURCE_PATH
  return QTest::qExec(&test, argc, argv);
}
#include "tst_owlwatchdog.moc"
