// SPDX-License-Identifier: BSD-3-Clause
// owl::thread (owl-stl's include/owl/thread): sptr, a shared pointer any
// thread reads or swaps, and signal, an HTalk whose slots each run on the
// thread of a chosen owl::async::Worker (the user, 2026-12-15: "Tambem
// adiciona owl::thread::sptr owl::thread::signal").
#include <owl/async/worker.h>
#include <owl/thread/signal.h>
#include <owl/thread/sptr.h>

#include <QList>
#include <QObject>
#include <QTest>
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace {

using owl::async::Worker;

/** A value that reads the slot it lives in when it goes. */
struct ReadsBackWhenGone {
  owl::thread::sptr<ReadsBackWhenGone>* slot = nullptr;
  ~ReadsBackWhenGone() {
    if (slot != nullptr) static_cast<void>(slot->load());
  }
};

/** A receiver whose slot records where and with what it was called. */
struct Receiver {
  std::mutex mutex;
  QList<int> values;
  std::thread::id where;
  void take(int value) {
    const std::scoped_lock lock(mutex);
    values.append(value);
    where = std::this_thread::get_id();
  }
};

std::atomic<int> g_free_calls = 0;
void countCall(int /*value*/) { ++g_free_calls; }

}  // namespace

class TestOwlThread : public QObject {
  Q_OBJECT

 private slots:
  void anEmptySlotHoldsNothing() {
    const owl::thread::sptr<int> slot;
    QVERIFY(!slot);
    QVERIFY(slot.load() == nullptr);
  }

  void aLoadSeesTheLastStore() {
    owl::thread::sptr<int> slot;
    slot.store(std::make_shared<int>(1));
    QCOMPARE(*slot.load(), 1);
    QCOMPARE(*slot.emplace(2), 2);
    QCOMPARE(*slot.load(), 2);
  }

  // A reader keeps the value it loaded after the slot moves on.
  void aReaderKeepsWhatItLoaded() {
    owl::thread::sptr<int> slot(std::make_shared<int>(7));
    const std::shared_ptr<int> held = slot.load();
    const std::shared_ptr<int> old = slot.exchange(std::make_shared<int>(8));
    QCOMPARE(*held, 7);
    QCOMPARE(old, held);
    QCOMPARE(*slot.load(), 8);
  }

  // The old value goes outside the slot's lock: its destructor may read the
  // slot without a deadlock.
  void theOldValueGoesOutsideTheLock() {
    owl::thread::sptr<ReadsBackWhenGone> slot;
    auto first = std::make_shared<ReadsBackWhenGone>();
    first->slot = &slot;
    slot.store(std::move(first));
    slot.store(nullptr);
    QVERIFY(!slot);
  }

  void compareExchangeSwapsOnlyTheExpected() {
    owl::thread::sptr<int> slot(std::make_shared<int>(1));
    std::shared_ptr<int> expected = std::make_shared<int>(1);  // Not it.
    QVERIFY(!slot.compare_exchange(expected, std::make_shared<int>(2)));
    QCOMPARE(expected, slot.load());  // Told what it holds.
    QVERIFY(slot.compare_exchange(expected, std::make_shared<int>(3)));
    QCOMPARE(*slot.load(), 3);
  }

  // update() copies, changes the copy and publishes it; threads updating at
  // once lose none of their changes.
  void updatesFromManyThreadsAddUp() {
    owl::thread::sptr<int> slot(std::make_shared<int>(0));
    const std::shared_ptr<int> before = slot.load();
    {
      std::vector<std::jthread> threads;
      for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&slot] {
          for (int i = 0; i < 500; ++i)
            slot.update([](int& value) { ++value; });
        });
      }
    }
    QCOMPARE(*slot.load(), 2000);
    QCOMPARE(*before, 0);  // Copy on write: a reader's value never changes.
  }

  // A slot with no worker runs at once, on the thread that says.
  void aDirectSlotRunsOnTheCaller() {
    g_free_calls = 0;
    owl::thread::signal<void(int)> said;
    QVERIFY(said.connect<&countCall>());
    said.say(1);
    said(2);
    QCOMPARE(g_free_calls.load(), 2);
  }

  // A slot connected with a worker runs on the worker's thread, in the
  // order said, with the arguments copied.
  void aQueuedSlotRunsOnItsWorker() {
    Receiver receiver;
    Worker worker;
    owl::thread::signal<void(int)> said;
    QVERIFY((said.connect<&Receiver::take>(receiver, worker)));
    for (int i = 0; i < 50; ++i) said.say(i);
    worker.flush();
    const std::scoped_lock lock(receiver.mutex);
    QCOMPARE(receiver.values.size(), 50);
    for (int i = 0; i < 50; ++i) QCOMPARE(receiver.values.at(i), i);
    QVERIFY(receiver.where != std::this_thread::get_id());
  }

  // Said from many threads at once: every call arrives once.
  void manyThreadsSayingLoseNothing() {
    Receiver receiver;
    Worker worker;
    owl::thread::signal<void(int)> said;
    QVERIFY((said.connect<&Receiver::take>(receiver, worker)));
    {
      std::vector<std::jthread> threads;
      for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&said] {
          for (int i = 0; i < 250; ++i) said.say(i);
        });
      }
    }
    worker.flush();
    const std::scoped_lock lock(receiver.mutex);
    QCOMPARE(receiver.values.size(), 1000);
  }

  // After disconnect() returns, no call is left for the receiver: it may go.
  void disconnectWaitsForWhatIsQueued() {
    auto receiver = std::make_unique<Receiver>();
    Worker worker;
    owl::thread::signal<void(int)> said;
    QVERIFY((said.connect<&Receiver::take>(*receiver, worker)));
    worker.post(
        [] { std::this_thread::sleep_for(std::chrono::milliseconds(30)); });
    said.say(1);
    QVERIFY((said.disconnect<&Receiver::take>(*receiver)));
    {
      const std::scoped_lock lock(receiver->mutex);
      QCOMPARE(receiver->values.size(), 1);  // Ran before disconnect ended.
    }
    receiver.reset();
    said.say(2);  // Reaches nobody.
    worker.flush();
    QVERIFY(said.empty());
  }

  void aFullSignalRefusesTheNext() {
    owl::thread::signal<void(int), 2> said;
    QVERIFY(said.connect<&countCall>());
    Receiver receiver;
    QVERIFY(said.connect<&Receiver::take>(receiver));
    Receiver other;
    QVERIFY(!said.connect<&Receiver::take>(other));
    QCOMPARE(said.size(), std::size_t{2});
  }
};

QTEST_MAIN(TestOwlThread)
#include "tst_owlthread.moc"
