// SPDX-License-Identifier: BSD-3-Clause
// Every thumbnail at once (ThumbCache; the user, 2026-12-24): each file once,
// on every thread, until the end, a stop or no more room. The files here are
// names, and making one is what the test says.

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QMutex>
#include <QMutexLocker>
#include <QSet>
#include <QSignalSpy>
#include <QTest>
#include <QThread>
#include <QUrl>
#include <algorithm>
#include <atomic>
#include <memory>

#include "thumbcache.h"

using owl::media::thumbs::ThumbCache;
using owl::media::thumbs::ThumbService;
using PageMade = ThumbService::PageMade;

namespace {

// What the threads did, and how the next file goes.
struct Bench {
  int files = 0;
  int ms = 0;            /**< Each file takes. */
  int first_ms = 0;      /**< The first file takes, if longer. */
  int no_picture_at = 0; /**< Every so many files, one has none; 0: never. */
  int full_after = 0; /**< This many files and the room is spent; 0: never. */
  bool of_storage = false;  // Then: the phone's, not the pages' limit.
  std::atomic<int> calls = 0;
  std::atomic<int> at_once = 0;
  std::atomic<int> most_at_once = 0;
  QMutex mutex;
  QHash<QUrl, int> times;
  QSet<QThread*> threads;
};

std::unique_ptr<Bench>& bench() {
  static std::unique_ptr<Bench> bench;
  return bench;
}

QList<QUrl> missing() {
  QList<QUrl> files;
  for (int i = 0; i < bench()->files; ++i) {
    files.append(QUrl(QStringLiteral("file:///%1.jpg").arg(i)));
  }
  return files;
}

PageMade make(const QUrl& source) {
  Bench& b = *bench();
  const int call = ++b.calls;
  const int now = ++b.at_once;
  int most = b.most_at_once;
  while (now > most && !b.most_at_once.compare_exchange_weak(most, now)) {
  }
  {
    const QMutexLocker lock(&b.mutex);
    ++b.times[source];
    b.threads.insert(QThread::currentThread());
  }
  const int ms = call == 1 ? std::max(b.ms, b.first_ms) : b.ms;
  if (ms > 0) QThread::msleep(static_cast<unsigned long>(ms));
  --b.at_once;
  if (b.full_after > 0 && call > b.full_after) {
    return b.of_storage ? PageMade::kNoStorage : PageMade::kFull;
  }
  if (b.no_picture_at > 0 && call % b.no_picture_at == 0) {
    return PageMade::kNoPicture;
  }
  return PageMade::kMade;
}

constexpr ThumbCache::Source kSource{.missing = &missing, .make = &make};

}  // namespace

class TestThumbCache : public QObject {
  Q_OBJECT

 private slots:
  void init() { bench() = std::make_unique<Bench>(); }

  void eachFileOnceOnEveryThread() {
    bench()->files = 200;
    bench()->ms = 2;
    bench()->no_picture_at = 10;
    ThumbCache cache(kSource, 6);
    const QSignalSpy stages(&cache, &ThumbCache::stageChanged);
    cache.start();
    QVERIFY(cache.running());
    cache.start();  // A second tap: the same run.
    QTRY_COMPARE_WITH_TIMEOUT(cache.stage(), ThumbCache::Finished, 10000);
    QCOMPARE(cache.total(), 200);
    QCOMPARE(cache.done(), 200);
    QCOMPARE(cache.without(), 20);
    QCOMPARE(bench()->times.size(), 200);
    for (const int times : std::as_const(bench()->times)) QCOMPARE(times, 1);
    QCOMPARE(bench()->threads.size(), 6);
    QCOMPARE(bench()->most_at_once.load(), 6);
    QCOMPARE(stages.count(), 3);  // Looking, Making, Finished.
    QVERIFY(!cache.running());
    QCOMPARE(cache.leftMs(), -1.0);
  }

  void itSaysHowLongIsLeft() {
    bench()->files = 100;
    bench()->ms = 20;
    ThumbCache cache(kSource, 2);
    const QSignalSpy told(&cache, &ThumbCache::progressChanged);
    cache.start();
    QTRY_VERIFY_WITH_TIMEOUT(cache.done() >= 20, 5000);
    // 80 files at most, 20 ms each, two at a time: 800 ms on a free machine.
    QVERIFY(cache.leftMs() > 200);
    QVERIFY(cache.leftMs() < 20000);
    QTRY_COMPARE_WITH_TIMEOUT(cache.stage(), ThumbCache::Finished, 20000);
    QVERIFY(told.count() >= 3);
  }

  // The live update's text: how far, and a file some thread is on.
  void theNotificationNamesTheFile() {
    bench()->files = 40;
    bench()->ms = 20;
    ThumbCache cache(kSource, 2);
    QVERIFY(cache.notificationText().isEmpty());
    cache.start();
    QVERIFY(cache.notificationText().isEmpty());  // Looking: no file yet.
    QTRY_VERIFY(cache.done() >= 4);
    const QStringList words =
        cache.notificationText().split(QStringLiteral(" · "));
    QCOMPARE(words.size(), 2);
    QVERIFY2(words.first().endsWith(QStringLiteral(" of 40")),
             qPrintable(words.first()));
    QVERIFY(words.last().endsWith(QStringLiteral(".jpg")));
    // Files are taken in order, two at once: the last one taken.
    const int file = words.last().chopped(4).toInt();
    QVERIFY(file >= words.first().section(QLatin1Char(' '), 0, 0).toInt() - 1);
    QVERIFY(file <= cache.done() + 2);
    QTRY_COMPARE_WITH_TIMEOUT(cache.stage(), ThumbCache::Finished, 5000);
    QVERIFY(cache.notificationText().isEmpty());
  }

  // A long video taken first is what the others leave behind: the file still
  // being made is named, not the last one taken, which is done.
  void theNotificationNamesTheOneLeft() {
    bench()->files = 10;
    bench()->first_ms = 1500;
    ThumbCache cache(kSource, 2);
    cache.start();
    QTRY_COMPARE(cache.done(), 9);
    QTRY_COMPARE_WITH_TIMEOUT(cache.notificationText(),
                              QStringLiteral("9 of 10 · 0.jpg"), 1000);
    QCOMPARE(cache.done(), 9);
    QTRY_COMPARE_WITH_TIMEOUT(cache.stage(), ThumbCache::Finished, 5000);
  }

  // Each thread ends the file it is on, and the next run takes what is left.
  void stopKeepsWhatWasMade() {
    bench()->files = 1000;
    bench()->ms = 5;
    ThumbCache cache(kSource, 4);
    cache.start();
    QTRY_VERIFY(cache.done() >= 8);
    cache.stop();
    QTRY_COMPARE(cache.stage(), ThumbCache::Stopped);
    QVERIFY(cache.done() < 100);
    QCOMPARE(bench()->at_once.load(), 0);
    const int calls = bench()->calls;
    QTest::qWait(50);
    QCOMPARE(bench()->calls.load(), calls);
    bench()->files = 3;
    cache.start();
    QTRY_COMPARE(cache.stage(), ThumbCache::Finished);
    QCOMPARE(cache.done(), 3);
  }

  void stoppedWhileItLooks() {
    bench()->files = 50;
    ThumbCache cache(kSource, 4);
    cache.start();
    cache.stop();
    QTRY_COMPARE(cache.stage(), ThumbCache::Stopped);
    QCOMPARE(bench()->calls.load(), 0);
  }

  void noMoreRoomEndsIt() {
    bench()->files = 500;
    bench()->ms = 1;
    bench()->full_after = 30;
    ThumbCache cache(kSource, 4);
    cache.start();
    QTRY_COMPARE(cache.stage(), ThumbCache::Full);
    QCOMPARE(cache.done(), 30);
    QVERIFY(bench()->calls <= 34);
    QVERIFY(!cache.storageSpent());
    // The phone's storage, said apart (the user, 2026-12-24: "ele fala que
    // acabou o espaço").
    bench()->calls = 0;
    bench()->of_storage = true;
    cache.start();
    QTRY_COMPARE(cache.stage(), ThumbCache::Full);
    QVERIFY(cache.storageSpent());
  }

  void nothingMissing() {
    ThumbCache cache(kSource, 4);
    cache.start();
    QTRY_COMPARE(cache.stage(), ThumbCache::Finished);
    QCOMPARE(cache.total(), 0);
  }

  // The app quits meanwhile: no thread outlives it.
  void goneWhileItRuns() {
    bench()->files = 1000;
    bench()->ms = 5;
    {
      ThumbCache cache(kSource, 4);
      cache.start();
      QTRY_VERIFY(bench()->calls >= 4);
    }
    QCOMPARE(bench()->at_once.load(), 0);
  }
};

QTEST_GUILESS_MAIN(TestThumbCache)
#include "tst_thumbcache.moc"
