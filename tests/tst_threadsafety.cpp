// SPDX-License-Identifier: BSD-3-Clause

#include <QMutex>
#include <QTest>
#include <QWaitCondition>
#include <thread>

#include "threadsafety.h"

namespace {

using owl::core::Mutex;
using owl::core::MutexLocker;

// Whether another thread gets mutex now. Through QMutex, which the analysis
// doesn't follow: the test's own lock and unlock aren't the code under test.
bool freeFromAnotherThread(QMutex& mutex) {
  bool got = false;
  std::thread other([&mutex, &got] {
    got = mutex.tryLock();
    if (got) mutex.unlock();
  });
  other.join();
  return got;
}

// A flag one thread sets and another waits for, as LogFile's writer does.
struct Shared {
  Mutex mutex;
  QWaitCondition wake;
  bool ready OWL_GUARDED_BY(mutex) = false;
};

}  // namespace

// threadsafety.h's lock and locker: what clang's analysis can't see, that
// they lock for real (the analysis, -Werror=thread-safety, is the build's).
class TestThreadSafety : public QObject {
  Q_OBJECT

 private slots:
  // The locker holds its mutex from its construction to its end.
  void holdsUntilItsEnd() {
    Mutex mutex;
    QVERIFY(freeFromAnotherThread(mutex));
    {
      const MutexLocker lock(&mutex);
      QVERIFY(!freeFromAnotherThread(mutex));
    }
    QVERIFY(freeFromAnotherThread(mutex));
  }

  // Mutex is a QMutex to Qt: a QWaitCondition waits on it, and gives it back
  // held, so the guarded flag is read under its lock.
  void waitsOnItWithQWaitCondition() {
    Shared shared;
    std::thread setter;
    bool seen = false;
    {
      const MutexLocker lock(&shared.mutex);
      setter = std::thread([&shared] {
        {
          const MutexLocker setter_lock(&shared.mutex);
          shared.ready = true;
        }
        shared.wake.wakeAll();
      });
      while (!shared.ready) shared.wake.wait(&shared.mutex);
      seen = shared.ready;
    }
    setter.join();
    QVERIFY(seen);
  }
};

QTEST_GUILESS_MAIN(TestThreadSafety)
#include "tst_threadsafety.moc"
