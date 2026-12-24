// SPDX-License-Identifier: BSD-3-Clause

#include <QElapsedTimer>
#include <QObject>
#include <QTest>

#include "usage.h"

// What the app and the phone are using (src/media/stats/usage.h).
using owl::media::stats::cpuShare;
using owl::media::stats::memoryFigure;
using owl::media::stats::readUsage;
using owl::media::stats::Usage;

namespace {
constexpr qint64 kSecond = 1'000'000'000;
}  // namespace

class TestUsage : public QObject {
  Q_OBJECT

 private slots:
  void theShareIsOfTheWholeProcessor() {
    const Usage before{
        .at_ns = 10 * kSecond, .cpu_ns = 5 * kSecond, .cores = 8};
    Usage now{.at_ns = 12 * kSecond, .cpu_ns = 9 * kSecond, .cores = 8};
    // Two cores' worth of eight.
    QCOMPARE(cpuShare(before, now).value_or(-1), 0.25);
    // More than there is (the clocks are read one after the other): all of it.
    now.cpu_ns = 100 * kSecond;
    QCOMPARE(cpuShare(before, now).value_or(-1), 1.0);
    QVERIFY(!cpuShare(before, before).has_value());
  }

  void theMemoryByName() {
    const QByteArray meminfo =
        "MemTotal:        5798216 kB\n"
        "MemFree:          123456 kB\n"
        "MemAvailable:    2202008 kB\n";
    QCOMPARE(memoryFigure(meminfo, "MemTotal"), 5798216LL * 1024);
    QCOMPARE(memoryFigure(meminfo, "MemAvailable"), 2202008LL * 1024);
    QCOMPARE(memoryFigure(meminfo, "Mem"), 0);
    QCOMPARE(memoryFigure({}, "MemTotal"), 0);
  }

  // This test's own process, busy for a while.
  void thisProcess() {
    const Usage before = readUsage();
    QVERIFY(before.cores >= 1);
    QVERIFY(before.resident > 1'000'000);
    QVERIFY(before.total > before.free);
    QVERIFY(before.free > 0);
    QVERIFY(!before.battery.has_value());  // Android's to say.
    QElapsedTimer busy;
    busy.start();
    while (busy.elapsed() < 50) {
    }
    const Usage now = readUsage();
    QVERIFY(now.cpu_ns > before.cpu_ns);
    const double share = cpuShare(before, now).value_or(-1);
    QVERIFY(share > 0);
    QVERIFY(share <= 1);
  }
};

QTEST_GUILESS_MAIN(TestUsage)
#include "tst_usage.moc"
