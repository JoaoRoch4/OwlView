// SPDX-License-Identifier: BSD-3-Clause
// The files ticked for an operation on many (Selection, 2026-12-24).

#include <QList>
#include <QSignalSpy>
#include <QTest>
#include <QUrl>

#include "selection.h"

using owl::storage::Selection;

namespace {
QUrl file(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral("/m/") + QLatin1String(name));
}
}  // namespace

class TestSelection : public QObject {
  Q_OBJECT

 private slots:
  void tickedInOrder() {
    Selection selection;
    const QSignalSpy changed(&selection, &Selection::changed);
    QVERIFY(!selection.active());
    selection.toggle(file("b"));
    selection.toggle(file("a"));
    selection.toggle(file("c"));
    QCOMPARE(selection.sources(), (QList{file("b"), file("a"), file("c")}));
    selection.toggle(file("a"));
    QCOMPARE(selection.sources(), (QList{file("b"), file("c")}));
    QVERIFY(selection.has(file("b")) && !selection.has(file("a")));
    selection.toggle(QUrl());
    QCOMPARE(selection.count(), 2);
    QCOMPARE(changed.count(), 4);
    QCOMPARE(selection.revision(), 4);
  }

  void allAtOnceIsToldOnce() {
    Selection selection;
    selection.toggle(file("a"));
    const QSignalSpy changed(&selection, &Selection::changed);
    selection.add({file("a"), file("b"), file("b"), file("c"), QUrl()});
    QCOMPARE(selection.count(), 3);
    QCOMPARE(changed.count(), 1);
    selection.add({file("a")});
    QCOMPARE(changed.count(), 1);
    selection.clear();
    QVERIFY(!selection.active() && !selection.has(file("a")));
    selection.clear();
    QCOMPARE(changed.count(), 2);
  }

  // What happens to a file ticked: gone, it leaves; renamed, it stays where
  // it was.
  void theyFollowTheirFiles() {
    Selection selection;
    selection.add({file("a"), file("b"), file("c")});
    selection.move(file("b"), file(".b"));
    QCOMPARE(selection.sources(), (QList{file("a"), file(".b"), file("c")}));
    QVERIFY(selection.has(file(".b")) && !selection.has(file("b")));
    selection.remove(file("a"));
    selection.remove(file("nowhere"));
    selection.move(file("nowhere"), file("x"));
    selection.move(file(".b"), file("c"));  // Onto one ticked already.
    QCOMPARE(selection.sources(), QList{file("c")});
  }
};

QTEST_GUILESS_MAIN(TestSelection)
#include "tst_selection.moc"
