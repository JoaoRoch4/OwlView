// SPDX-License-Identifier: BSD-3-Clause

#include <owl/async/registry.h>

#include <QElapsedTimer>
#include <QTest>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>

#include "modalthread.h"

// A modal's own thread (src/core/modalthread.h): made at the opening, ended
// at the closing, without the GUI waiting.
using owl::core::ModalThread;
using namespace std::chrono_literals;

namespace {

bool alive() {
  return std::ranges::any_of(owl::async::threads(), [](const auto& thread) {
    return thread.name == "a window";
  });
}

}  // namespace

class TestModalThread : public QObject {
  Q_OBJECT

 private slots:
  void itLivesWhileTheModalIsOpen() {
    ModalThread modal("a window");
    QVERIFY(!modal.isOpen());
    QVERIFY(!alive());
    modal.open();
    std::atomic<bool> elsewhere = false;
    modal.post([&elsewhere, here = std::this_thread::get_id()] {
      elsewhere = std::this_thread::get_id() != here;
    });
    QTRY_VERIFY(elsewhere);
    QVERIFY(alive());
    modal.close();
    QVERIFY(!modal.isOpen());
    ModalThread::finishAll();
    QVERIFY(!alive());
  }

  // Slow work under way: close() returns at once, the work hears of it by
  // asked_to_die(), and finishAll() waits for its end.
  void closingDoesntWaitForSlowWork() {
    ModalThread modal("a window");
    std::atomic<bool> up = false;
    std::atomic<bool> died = false;
    modal.post([&up, &died] {
      up = true;
      while (!owl::async::asked_to_die()) std::this_thread::sleep_for(1ms);
      std::this_thread::sleep_for(200ms);
      died = true;
    });
    QTRY_VERIFY(up);
    QElapsedTimer timer;
    timer.start();
    modal.close();
    QVERIFY(timer.elapsed() < 150);
    QVERIFY(!died);
    ModalThread::finishAll();
    QVERIFY(died);
    QVERIFY(!alive());
  }

  // What was posted and not begun when it closed still runs, once.
  void nothingPostedIsLost() {
    std::atomic<int> ran = 0;
    {
      ModalThread modal("a window");
      for (int i = 0; i < 50; ++i) modal.post([&ran] { ++ran; });
    }
    ModalThread::finishAll();
    QCOMPARE(ran, 50);
  }
};

QTEST_GUILESS_MAIN(TestModalThread)
#include "tst_modalthread.moc"
