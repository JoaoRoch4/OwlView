// SPDX-License-Identifier: BSD-3-Clause
// The memory free for Prioritize downloads: MemAvailable off Android, and
// whether Android's memory limiter killed the app's last run (Android 17).
#include <QObject>
#include <QTest>

#include "core/freememory.h"

class TestFreeMemory : public QObject {
  Q_OBJECT

 private slots:
  void memAvailable() {
    QCOMPARE(owl::core::memAvailableFromMeminfo(
                 "MemTotal:        5600000 kB\nMemAvailable:   2100000 kB\n"),
             2100000LL * 1024);
    QCOMPARE(owl::core::memAvailableFromMeminfo(""), 0LL);
  }

  // REASON_MEMORY_LIMITER (17) on 37.2; REASON_OTHER (13) with
  // "MemoryLimiter" in the description on 37 and 37.1.
  void memoryLimiterExit() {
    QVERIFY(owl::core::isMemoryLimiterExit(17, ""));
    QVERIFY(owl::core::isMemoryLimiterExit(13, "MemoryLimiter:AnonSwap"));
    QVERIFY(!owl::core::isMemoryLimiterExit(13, "crash"));
    QVERIFY(!owl::core::isMemoryLimiterExit(3, "MemoryLimiter"));
  }

  // Off Android, no limiter: nothing to say.
  void noLimiterOffAndroid() {
    QVERIFY(owl::core::lastMemoryLimiterExit().isEmpty());
  }
};

QTEST_GUILESS_MAIN(TestFreeMemory)
#include "tst_freememory.moc"
