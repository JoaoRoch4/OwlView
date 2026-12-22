// SPDX-License-Identifier: BSD-3-Clause
// The notifications' calls to Android (LatestCall): off the asking thread, in
// order, and only the newest of those still waiting.

#include <QObject>
#include <QSemaphore>
#include <QTest>
#include <QThread>
#include <atomic>

#include "latestcall.h"

using owl::android::notify::LatestCall;

class TestLatestCall : public QObject {
  Q_OBJECT

 private slots:
  // The stall of 2026-12-22: the GUI waited for Android's answer.
  void postingDoesNotWait() {
    QSemaphore answer;
    std::atomic<QThread*> caller = nullptr;
    LatestCall calls("test calls");
    calls.post([&] {
      caller = QThread::currentThread();
      answer.acquire();
    });
    QTRY_VERIFY(caller.load() != nullptr);
    QVERIFY(caller.load() != QThread::currentThread());
    answer.release();
  }

  // Android slow, progress going on: one call for all that came meanwhile.
  void onlyTheNewestWaits() {
    QSemaphore begun;
    QSemaphore answer;
    std::atomic<int> ran = 0;
    std::atomic<int> last = 0;
    LatestCall calls("test calls");
    calls.post([&] {
      begun.release();
      answer.acquire();
      ++ran;
    });
    begun.acquire();
    for (int percent = 1; percent <= 50; ++percent) {
      calls.post([&ran, &last, percent] {
        ++ran;
        last = percent;
      });
    }
    answer.release();
    QTRY_COMPARE(last.load(), 50);
    QCOMPARE(ran.load(), 2);
    calls.post([&last] { last = 51; });  // Still at work after that.
    QTRY_COMPARE(last.load(), 51);
  }

  // The player's hide() as the app closes is one of these.
  void theLastOneRunsBeforeItGoes() {
    std::atomic<bool> hidden = false;
    {
      LatestCall calls("test calls");
      calls.post([] { QThread::msleep(50); });
      calls.post([&hidden] { hidden = true; });
    }
    QVERIFY(hidden.load());
  }
};

QTEST_GUILESS_MAIN(TestLatestCall)
#include "tst_latestcall.moc"
