// SPDX-License-Identifier: BSD-3-Clause

#include <QTest>
#include <optional>

#include "byteranges.h"

using owl::connection::web::ByteRanges;

// The pieces of a video that came, in any order.
class TestByteRanges : public QObject {
  Q_OBJECT

 private slots:
  void emptyHasNothing() {
    const ByteRanges ranges;
    QCOMPARE(ranges.endFrom(0), 0);
    QCOMPARE(ranges.endFrom(50), 50);
    QCOMPARE(ranges.count(), 0);
    QVERIFY((ranges.holeFrom(0, 100) == ByteRanges::Range{0, 100}));
  }

  void touchingPiecesAreOne() {
    ByteRanges ranges;
    ranges.add(0, 10);
    ranges.add(20, 30);
    QCOMPARE(ranges.endFrom(0), 10);
    QVERIFY((ranges.holeFrom(5, 100) == ByteRanges::Range{10, 20}));
    ranges.add(10, 20);
    QCOMPARE(ranges.endFrom(0), 30);
    QCOMPARE(ranges.count(), 30);
  }

  void onePieceOverOthers() {
    ByteRanges ranges;
    ranges.add(10, 20);
    ranges.add(30, 40);
    ranges.add(50, 60);
    ranges.add(5, 55);
    QCOMPARE(ranges.endFrom(5), 60);
    QCOMPARE(ranges.count(), 55);
    ranges.add(20, 25);  // Already there.
    QCOMPARE(ranges.count(), 55);
    ranges.add(70, 70);  // Nothing.
    QCOMPARE(ranges.count(), 55);
  }

  void wholeHasNoHole() {
    ByteRanges ranges;
    ranges.add(50, 100);
    QVERIFY(!ranges.holeFrom(60, 100));
    QVERIFY((ranges.holeFrom(0, 100) == ByteRanges::Range{0, 50}));
    ranges.add(0, 50);
    QVERIFY(!ranges.holeFrom(0, 100));
  }
};

QTEST_APPLESS_MAIN(TestByteRanges)
#include "tst_byteranges.moc"
