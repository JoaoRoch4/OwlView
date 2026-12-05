// SPDX-License-Identifier: BSD-3-Clause

#include <QTest>

#include "timetext.h"

class TestTimeText : public QObject {
  Q_OBJECT

 private slots:
  void minutesAndSecondsThenHours() {
    QCOMPARE(owl::presentation::ui::clockText(0), QStringLiteral("00:00"));
    QCOMPARE(owl::presentation::ui::clockText(239'000),
             QStringLiteral("03:59"));
    QCOMPARE(owl::presentation::ui::clockText(3'599'999),
             QStringLiteral("59:59"));
    QCOMPARE(owl::presentation::ui::clockText(3'723'000),
             QStringLiteral("1:02:03"));
    QCOMPARE(owl::presentation::ui::clockText(-5'000), QStringLiteral("00:00"));
  }

  // FileActions' info went through QTime, which wraps at 24 hours: a 25-hour
  // recording read 1:00:00 (2026-10-25).
  void pastADay() {
    QCOMPARE(owl::presentation::ui::clockText(qint64{25} * 3'600'000),
             QStringLiteral("25:00:00"));
  }

  // The seek bar's: always hours. Its QML counted the minutes whole, so an
  // hour and two minutes in read 01:62:03 (2026-10-25).
  void longClockAlwaysHasHours() {
    QCOMPARE(owl::presentation::ui::longClockText(239'000),
             QStringLiteral("00:03:59"));
    QCOMPARE(owl::presentation::ui::longClockText(3'723'000),
             QStringLiteral("01:02:03"));
    QCOMPARE(owl::presentation::ui::TimeText::longClock(3'723'000.0),
             QStringLiteral("01:02:03"));
  }
};

QTEST_MAIN(TestTimeText)
#include "tst_timetext.moc"
