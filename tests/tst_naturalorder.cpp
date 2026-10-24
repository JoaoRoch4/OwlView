// SPDX-License-Identifier: BSD-3-Clause

#include <QRandomGenerator>
#include <QString>
#include <QStringList>
#include <QTest>
#include <algorithm>

#include "naturalorder.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
class TestNaturalOrder : public QObject {
  Q_OBJECT

 private slots:
  void numbersCompareAsNumbers() {
    QVERIFY(naturalLess(u"ep2", u"ep10"));
    QVERIFY(!naturalLess(u"ep10", u"ep2"));
    QVERIFY(naturalLess(u"9", u"10"));
    QVERIFY(naturalLess(u"a2b", u"a2c"));
    QVERIFY(naturalLess(u"a2c", u"a10b"));
    // Longer than any integer type.
    QVERIFY(
        naturalLess(u"x99999999999999999999999", u"x100000000000000000000000"));
  }

  void caseDoesNotDecideUnlessAllElseIsEqual() {
    QVERIFY(naturalLess(u"apple", u"Banana"));
    QVERIFY(naturalLess(u"Ep2", u"ep10"));
    QVERIFY(naturalLess(u"Apple", u"apple"));
    QVERIFY(!naturalLess(u"apple", u"Apple"));
    // Case only matters where nothing else differs.
    QVERIFY(naturalLess(u"apple1", u"Apple2"));
  }

  void leadingZerosOnlyBreakTies() {
    QVERIFY(naturalLess(u"file1", u"file01"));
    QVERIFY(naturalLess(u"file01", u"file2"));
    QVERIFY(naturalLess(u"x0", u"x00"));
    QCOMPARE(naturalCompare(u"x007", u"x007"), 0);
  }

  void theShorterStartComesFirst() {
    QVERIFY(naturalLess(u"ep", u"ep1"));
    QVERIFY(naturalLess(u"ep1", u"ep1 part"));
    QCOMPARE(naturalCompare(u"", u""), 0);
    QVERIFY(naturalLess(u"", u"a"));
  }

  void sameTextIsEqual() {
    QCOMPARE(naturalCompare(u"Movie 3.mkv", u"Movie 3.mkv"), 0);
    QVERIFY(naturalCompare(u"Movie 3.mkv", u"movie 3.mkv") != 0);
  }

  void sortsAShowInOrder() {
    QStringList names{
        QStringLiteral("Show S01E10.mkv"), QStringLiteral("show s01e2.mkv"),
        QStringLiteral("Show S01E1.mkv"),  QStringLiteral("Show S02E01.mkv"),
        QStringLiteral("Extras"),          QStringLiteral("show s01e03.mkv")};
    std::ranges::sort(names, [](const QString& a, const QString& b) {
      return naturalLess(a, b);
    });
    QCOMPARE(names, QStringList({QStringLiteral("Extras"),
                                 QStringLiteral("Show S01E1.mkv"),
                                 QStringLiteral("show s01e2.mkv"),
                                 QStringLiteral("show s01e03.mkv"),
                                 QStringLiteral("Show S01E10.mkv"),
                                 QStringLiteral("Show S02E01.mkv")}));
  }

  // A strict weak order (std::sort needs one): irreflexive, antisymmetric
  // and transitive on a mix of digits, cases, zeros, other scripts' digits
  // and punctuation.
  void isAStrictWeakOrder() {
    const QStringList parts{
        QStringLiteral("a"),  QStringLiteral("A"),  QStringLiteral("b"),
        QStringLiteral("0"),  QStringLiteral("00"), QStringLiteral("1"),
        QStringLiteral("01"), QStringLiteral("9"),  QStringLiteral("10"),
        QStringLiteral("-"),  QStringLiteral("_"),  QStringLiteral("١"),
        QStringLiteral("é"),  QStringLiteral(" ")};
    QRandomGenerator random(42);
    QStringList names;
    for (int n = 0; n < 60; ++n) {
      QString name;
      const int length = 1 + static_cast<int>(random.bounded(4));
      for (int k = 0; k < length; ++k) {
        name += parts.at(static_cast<int>(random.bounded(parts.size())));
      }
      names.append(name);
    }
    for (const QString& a : names) {
      QVERIFY(!naturalLess(a, a));
      for (const QString& b : names) {
        QCOMPARE(naturalCompare(a, b) < 0, naturalCompare(b, a) > 0);
        if (!naturalLess(a, b)) continue;
        for (const QString& c : names) {
          if (naturalLess(b, c))
            QVERIFY2(naturalLess(a, c), qPrintable(a + u" " + b + u" " + c));
        }
      }
    }
  }
};

QTEST_MAIN(TestNaturalOrder)
#include "tst_naturalorder.moc"
