// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>

#include "historylist.h"
#include "snapshotqueue.h"

namespace {

QUrl mediaUrl(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral("/m/") + QLatin1String(name));
}

}  // namespace

class TestSnapshotQueue : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  }

  void nextAndPreviousStayInIt() {
    SnapshotQueue q({mediaUrl("a"), mediaUrl("b"), mediaUrl("c")}, 1);
    QCOMPARE(q.currentIndex(), 1);
    QCOMPARE(q.nextIndex(), 2);
    QCOMPARE(q.previousIndex(), 0);
    q.setCurrentIndex(2);
    QCOMPARE(q.nextIndex(), -1);
    q.setLoop(true);
    QCOMPARE(q.nextIndex(), 0);
  }

  void shufflePicksAnother() {
    SnapshotQueue q({mediaUrl("a"), mediaUrl("b"), mediaUrl("c")}, 1);
    q.setShuffle(true);
    for (int i = 0; i < 20; ++i) {
      const int next = q.nextIndex();
      QVERIFY(next >= 0 && next < 3 && next != 1);
    }
  }

  // A folder's queue: the file plays at once, the listing comes later.
  void fillKeepsTheCurrent() {
    SnapshotQueue q({mediaUrl("ep2.mp4")}, 0);
    QSignalSpy current(&q, &PlayQueue::currentIndexChanged);
    q.fill({mediaUrl("ep1.mp4"), mediaUrl("ep2.mp4"), mediaUrl("ep3.mp4")});
    QCOMPARE(q.count(), 3);
    QCOMPARE(q.currentIndex(), 1);
    QCOMPARE(q.source(q.nextIndex()), mediaUrl("ep3.mp4"));
    QVERIFY(current.count() >= 1);
  }

  void fillWithoutTheCurrentPutsItFirst() {
    SnapshotQueue q({mediaUrl("x.mp4")}, 0);
    q.fill({mediaUrl("a.mp4"), mediaUrl("b.mp4")});
    QCOMPARE(q.count(), 3);
    QCOMPARE(q.source(0), mediaUrl("x.mp4"));
    QCOMPARE(q.currentIndex(), 0);
  }

  // Review focus 3: the history reorders as an entry plays; the frozen copy
  // doesn't.
  void historyReorderLeavesQueue() {
    HistoryList h;
    for (const char* n : {"c", "b", "a"}) h.record(mediaUrl(n), {});  // a b c
    SnapshotQueue q(h.sources(), 1);                                  // b
    h.record(mediaUrl("b"), {});                                      // b a c
    QCOMPARE(q.source(q.nextIndex()), mediaUrl("c"));
    QCOMPARE(q.source(q.previousIndex()), mediaUrl("a"));
  }

  void removingTheCurrentSaysSo() {
    SnapshotQueue q({mediaUrl("a"), mediaUrl("b")}, 0);
    QSignalSpy gone(&q, &PlayQueue::currentRemoved);
    q.remove(0);
    QCOMPARE(gone.count(), 1);
    QCOMPARE(q.currentIndex(), 0);
    QCOMPARE(q.source(0), mediaUrl("b"));
  }

  void insertNextGoesAfterTheCurrent() {
    SnapshotQueue q({mediaUrl("a"), mediaUrl("b")}, 0);
    q.insertNext({mediaUrl("x"), mediaUrl("y")});
    QCOMPARE(q.sources(), (QList<QUrl>{mediaUrl("a"), mediaUrl("x"),
                                       mediaUrl("y"), mediaUrl("b")}));
    QCOMPARE(q.currentIndex(), 0);
  }

  void savesAndRestores() {
    SnapshotQueue q({mediaUrl("a"), QUrl(QStringLiteral("https://x.test/v"))},
                    1);
    q.describe(QUrl(QStringLiteral("https://x.test/v")), QStringLiteral("T"),
               1000, QUrl());
    SnapshotQueue r({}, -1);
    r.restore(q.snapshot());
    QCOMPARE(r.count(), 2);
    QCOMPARE(r.currentIndex(), 1);
    QCOMPARE(r.name(1), QStringLiteral("T"));
    QVERIFY(r.snapshot().playlist.empty());
  }

  void itIsOnlyToPlay() {
    SnapshotQueue q({mediaUrl("a"), mediaUrl("b")}, 0);
    QVERIFY(!q.reorderable());
    QVERIFY(!q.clearable());
    QVERIFY(!q.addable());
    q.move(0, 1);
    q.clear();
    QCOMPARE(q.source(0), mediaUrl("a"));
    QCOMPARE(q.count(), 2);
    QCOMPARE(q.resumeIndex(), 0);
  }

  void followsRenames() {
    SnapshotQueue q({QUrl::fromLocalFile(QStringLiteral("/m/S/ep1.mp4"))}, 0);
    QCOMPARE(q.relocate(QUrl::fromLocalFile(QStringLiteral("/m/S")),
                        QUrl::fromLocalFile(QStringLiteral("/m/T"))),
             1);
    QCOMPARE(q.source(0), QUrl::fromLocalFile(QStringLiteral("/m/T/ep1.mp4")));
    q.removeAt(QUrl::fromLocalFile(QStringLiteral("/m/T")));
    QCOMPARE(q.count(), 0);
    QCOMPARE(q.currentIndex(), -1);
  }
};

QTEST_MAIN(TestSnapshotQueue)
#include "tst_snapshotqueue.moc"
