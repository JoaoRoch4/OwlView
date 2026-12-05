// SPDX-License-Identifier: BSD-3-Clause

#include <QTest>

#include "enumor.h"

class TestEnumOr : public QObject {
  Q_OBJECT

 public:
  // Not contiguous, as an enum may grow: 3 is no value of it.
  enum Kind { First = 0, Second = 1, Fifth = 5 };
  Q_ENUM(Kind)

 private slots:
  void valuesOfTheEnumPass() {
    QCOMPARE(owl::core::enumOr(0, Second), First);
    QCOMPARE(owl::core::enumOr(5, First), Fifth);
  }

  // From another version, or a damaged file: the fallback.
  void othersFallBack() {
    QCOMPARE(owl::core::enumOr(3, Second), Second);
    QCOMPARE(owl::core::enumOr(-1, Second), Second);
    QCOMPARE(owl::core::enumOr(99, First), First);
  }
};

QTEST_MAIN(TestEnumOr)
#include "tst_enumor.moc"
