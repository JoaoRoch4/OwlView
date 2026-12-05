// SPDX-License-Identifier: BSD-3-Clause

#include <sys/resource.h>

#include <QTest>
#include <cerrno>
#include <thread>

#include "threadpriority.h"

namespace {

// The calling thread's nice (getpriority returns -1 for nice -1 too).
int niceHere() {
  errno = 0;
  return getpriority(PRIO_PROCESS, 0);
}

}  // namespace

class TestThreadPriority : public QObject {
  Q_OBJECT

 private slots:
  // The calling thread alone goes to nice 10; a thread it starts afterwards
  // inherits it (so only threads of their own may call it: one that starts
  // a shared pool's threads would hand them nice 10 for good).
  void lowersOnlyTheCallerAndWhatItStarts() {
    const int before = niceHere();
    if (before > 10) QSKIP("already nicer than 10");
    int lowered = -100;
    int started = -100;
    std::thread worker([&] {
      owl::core::lowerThisThread();
      lowered = niceHere();
      std::thread child([&] { started = niceHere(); });
      child.join();
    });
    worker.join();
    QCOMPARE(lowered, 10);
    QCOMPARE(started, 10);
    QCOMPARE(niceHere(), before);
  }
};

QTEST_MAIN(TestThreadPriority)
#include "tst_threadpriority.moc"
