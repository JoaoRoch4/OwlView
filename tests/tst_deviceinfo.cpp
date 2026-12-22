// SPDX-License-Identifier: BSD-3-Clause

// What the app runs on (src/core/deviceinfo.h), as far as a computer has it:
// the cores by speed, the instruction sets, and the GPU's lines kept.

#include <QList>
#include <QStringList>
#include <QTest>

#include "deviceinfo.h"

namespace deviceinfo = owl::core::deviceinfo;

class TestDeviceInfo : public QObject {
  Q_OBJECT

 private slots:
  void theCoresByTheirSpeed() {
    QCOMPARE(deviceinfo::cores({1900800, 1900800, 1900800, 1900800, 2400000,
                                2400000, 2400000, 2400000}),
             QStringLiteral("4 × 2.40 GHz + 4 × 1.90 GHz"));
    QCOMPARE(deviceinfo::cores({}), QString());
  }

  void theInstructionSetsOnce() {
    QCOMPARE(
        deviceinfo::cpuFeatures("processor\t: 0\nFeatures\t: fp asimd aes\n\n"
                                "processor\t: 1\nFeatures\t: fp asimd aes\n"),
        QStringLiteral("fp asimd aes"));
    QCOMPARE(deviceinfo::cpuFeatures("processor\t: 0\n"), QString());
  }

  void theGpuJoinsOnceItIsKnown() {
    const QStringList before = deviceinfo::lines();
    QVERIFY(before.size() >= 3);
    for (const QString& line : before) QVERIFY(line.contains(u':'));
    deviceinfo::setGpu({QStringLiteral("gpu: a test's")});
    QCOMPARE(deviceinfo::lines().last(), QStringLiteral("gpu: a test's"));
  }
};

QTEST_GUILESS_MAIN(TestDeviceInfo)
#include "tst_deviceinfo.moc"
