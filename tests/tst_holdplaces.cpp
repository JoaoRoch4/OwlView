// SPDX-License-Identifier: BSD-3-Clause

#include <QTest>
#include <QUrl>

#include "holdplaces.h"

using owl::media::thumbs::HoldPlaces;

// Where a held thumbnail's video plays on from, for a minute.
class TestHoldPlaces : public QObject {
  Q_OBJECT

 private slots:
  void keptForAMinute() {
    HoldPlaces places;
    const QUrl one(QStringLiteral("file:///m/1.mp4"));
    const QUrl two(QStringLiteral("file:///m/2.mp4"));
    QCOMPARE(places.at(one, 0), -1);
    QVERIFY(places.keepLifted(one, 42'000, 1000));
    QCOMPARE(places.at(one, 1000), 42'000);
    QCOMPARE(places.at(two, 1000), -1);
    QCOMPARE(places.at(one, 1000 + HoldPlaces::kLifeMs - 1), 42'000);
    QCOMPARE(places.at(one, 1000 + HoldPlaces::kLifeMs), -1);
    // A later hold starts the minute again.
    places.keep(one, 50'000, 30'000);
    QCOMPARE(places.at(one, 61'000), 50'000);
  }

  // Lifted at once: nothing worth keeping, and the older place stays. A rub
  // that took it to the start did mean the start.
  void aShortHoldKeepsTheOlderPlace() {
    HoldPlaces places;
    const QUrl one(QStringLiteral("file:///m/1.mp4"));
    QVERIFY(!places.keepLifted(one, 999, 0));
    QCOMPARE(places.at(one, 0), -1);
    places.keep(one, 42'000, 0);
    QVERIFY(!places.keepLifted(one, 300, 10));
    QCOMPARE(places.at(one, 10), 42'000);
    places.keep(one, 0, 20);
    QCOMPARE(places.at(one, 20), 0);
  }

  void forgottenAndExpired() {
    HoldPlaces places;
    const QUrl one(QStringLiteral("file:///m/1.mp4"));
    const QUrl two(QStringLiteral("file:///m/2.mp4"));
    places.keep(one, 5000, 0);
    places.keep(two, 6000, 10'000);
    places.forget(one);
    QCOMPARE(places.at(one, 1), -1);
    QVERIFY(!places.expire(HoldPlaces::kLifeMs));  // two has 10 s left.
    QCOMPARE(places.at(two, HoldPlaces::kLifeMs), 6000);
    QVERIFY(places.expire(HoldPlaces::kLifeMs + 10'000));
  }
};

QTEST_GUILESS_MAIN(TestHoldPlaces)
#include "tst_holdplaces.moc"
