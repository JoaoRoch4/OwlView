// SPDX-License-Identifier: BSD-3-Clause

#include <QObject>
#include <QTest>
#include <thread>

#include "processor.h"

// What the cores are, by libcpuid (src/core/processor.h). The computer that
// runs this has its own: its name is only checked to be there.
namespace processor = owl::core::processor;

class TestProcessor : public QObject {
  Q_OBJECT

  unsigned cores_ = 0; /**< Before anything asked the cores. */

 private slots:
  void initTestCase() { cores_ = std::thread::hardware_concurrency(); }

  void aPhonesTwoKinds() {
    const QString gold = QStringLiteral("Kryo Gold");
    const QString silver = QStringLiteral("Kryo Silver");
    QCOMPARE(processor::countedByName(
                 {silver, silver, silver, silver, gold, gold, gold, gold}),
             QStringLiteral("4 × Kryo Silver + 4 × Kryo Gold"));
    // A phone numbers its cores as it likes.
    QCOMPARE(processor::countedByName({gold, silver, gold}),
             QStringLiteral("2 × Kryo Gold + 1 × Kryo Silver"));
    QCOMPARE(processor::countedByName({}), QString());
  }

  void thisComputersOwn() {
    const QString names = processor::names();
#if defined(__x86_64__)
    QVERIFY2(names.contains(QStringLiteral(" × ")), qPrintable(names));
#endif
    QCOMPARE(processor::names(), names);
  }

  // Naming the cores moves the thread around them: it comes back free to run
  // on any. libcpuid alone leaves it stuck to the last one.
  void theThreadIsLeftFree() {
    static_cast<void>(processor::names());
    // Counted from the calling thread's own mask.
    QCOMPARE(std::thread::hardware_concurrency(), cores_);
  }

  void theSpeedsAreRealOnes() {
    // None in a container, whose kernel shows no cpufreq.
    for (const qint64 khz : processor::speedsNow()) QVERIFY(khz > 0);
  }
};

QTEST_GUILESS_MAIN(TestProcessor)
#include "tst_processor.moc"
