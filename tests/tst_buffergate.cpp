// SPDX-License-Identifier: BSD-3-Clause

#include <QTest>

#include "buffergate.h"

using owl::media::playback::BufferGate;

// When a video still coming from the web plays, and when it waits.
class TestBufferGate : public QObject {
  Q_OBJECT

 private slots:
  // It comes faster than it plays: a short wait is all.
  void aFastNetworkWaitsLittle() {
    const BufferGate gate;
    BufferGate::Look look{
        .ahead_ms = 4000, .left_ms = 600'000, .pace = 3, .rate = 1};
    QCOMPARE(gate.wanted(look), BufferGate::kLeastMs);
    QVERIFY(!gate.enough(look));
    look.ahead_ms = 5000;
    QVERIFY(gate.enough(look));
  }

  // At 0.8 of its pace, a minute lacks 12 s of it: those first.
  void aSlowOneWaitsForWhatWillLack() {
    const BufferGate gate;
    const BufferGate::Look look{
        .ahead_ms = 0, .left_ms = 60'000, .pace = 0.8, .rate = 1};
    QVERIFY(qAbs(gate.wanted(look) - 17'000) <= 1);
  }

  // Never forever: a most, twice as long each time it ran dry anyway.
  void theMostDoubles() {
    BufferGate gate;
    const BufferGate::Look look{
        .ahead_ms = 0, .left_ms = 3'600'000, .pace = 0.2, .rate = 1};
    QCOMPARE(gate.wanted(look), BufferGate::kMostMs);
    gate.ranDry();
    QCOMPARE(gate.wanted(look), 2 * BufferGate::kMostMs);
    gate.reset();
    QCOMPARE(gate.wanted(look), BufferGate::kMostMs);
  }

  // Near the end only what is left counts.
  void theEndIsEnough() {
    const BufferGate gate;
    const BufferGate::Look look{
        .ahead_ms = 1000, .left_ms = 1000, .pace = 0, .rate = 1};
    QVERIFY(gate.enough(look));
    QVERIFY(!BufferGate::dry(look));
  }

  // At 2x the same bytes last half as long.
  void theSpeedCounts() {
    const BufferGate gate;
    BufferGate::Look look{
        .ahead_ms = 2000, .left_ms = 600'000, .pace = 1.5, .rate = 1};
    QVERIFY(!BufferGate::dry(look));
    const qint64 normal = gate.wanted(look);
    look.rate = 2;
    QVERIFY(BufferGate::dry(look));
    QVERIFY(gate.wanted(look) > normal);
  }
};

QTEST_APPLESS_MAIN(TestBufferGate)
#include "tst_buffergate.moc"
