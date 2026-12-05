// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>
#include <memory>

#include "historylist.h"
#include "playlistmodel.h"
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
    owl::library::playlist::SnapshotQueue q(
        {mediaUrl("a"), mediaUrl("b"), mediaUrl("c")}, 1);
    QCOMPARE(q.currentIndex(), 1);
    QCOMPARE(q.nextIndex(), 2);
    QCOMPARE(q.previousIndex(), 0);
    q.setCurrentIndex(2);
    QCOMPARE(q.nextIndex(), -1);
    q.setLoop(true);
    QCOMPARE(q.nextIndex(), 0);
  }

  void shufflePicksAnother() {
    owl::library::playlist::SnapshotQueue q(
        {mediaUrl("a"), mediaUrl("b"), mediaUrl("c")}, 1);
    q.setShuffle(true);
    for (int i = 0; i < 20; ++i) {
      const int next = q.nextIndex();
      QVERIFY(next >= 0 && next < 3 && next != 1);
    }
  }

  // A folder's queue: the file plays at once, the listing comes later.
  void fillKeepsTheCurrent() {
    owl::library::playlist::SnapshotQueue q({mediaUrl("ep2.mp4")}, 0);
    QSignalSpy current(&q,
                       &owl::library::playlist::PlayQueue::currentIndexChanged);
    q.fill({mediaUrl("ep1.mp4"), mediaUrl("ep2.mp4"), mediaUrl("ep3.mp4")});
    QCOMPARE(q.count(), 3);
    QCOMPARE(q.currentIndex(), 1);
    QCOMPARE(q.source(q.nextIndex()), mediaUrl("ep3.mp4"));
    QVERIFY(current.count() >= 1);
  }

  void fillWithoutTheCurrentPutsItFirst() {
    owl::library::playlist::SnapshotQueue q({mediaUrl("x.mp4")}, 0);
    q.fill({mediaUrl("a.mp4"), mediaUrl("b.mp4")});
    QCOMPARE(q.count(), 3);
    QCOMPARE(q.source(0), mediaUrl("x.mp4"));
    QCOMPARE(q.currentIndex(), 0);
  }

  // Review focus 3: the history reorders as an entry plays; the frozen copy
  // doesn't.
  void historyReorderLeavesQueue() {
    owl::library::HistoryList h;
    for (const char* n : {"c", "b", "a"}) h.record(mediaUrl(n), {});  // a b c
    owl::library::playlist::SnapshotQueue q(h.sources(), 1);          // b
    h.record(mediaUrl("b"), {});                                      // b a c
    QCOMPARE(q.source(q.nextIndex()), mediaUrl("c"));
    QCOMPARE(q.source(q.previousIndex()), mediaUrl("a"));
  }

  void removingTheCurrentSaysSo() {
    owl::library::playlist::SnapshotQueue q({mediaUrl("a"), mediaUrl("b")}, 0);
    QSignalSpy gone(&q, &owl::library::playlist::PlayQueue::currentRemoved);
    q.remove(0);
    QCOMPARE(gone.count(), 1);
    QCOMPARE(q.currentIndex(), 0);
    QCOMPARE(q.source(0), mediaUrl("b"));
  }

  void insertNextGoesAfterTheCurrent() {
    owl::library::playlist::SnapshotQueue q({mediaUrl("a"), mediaUrl("b")}, 0);
    q.insertNext({mediaUrl("x"), mediaUrl("y")});
    QCOMPARE(q.sources(), (QList<QUrl>{mediaUrl("a"), mediaUrl("x"),
                                       mediaUrl("y"), mediaUrl("b")}));
    QCOMPARE(q.currentIndex(), 0);
  }

  void savesAndRestores() {
    owl::library::playlist::SnapshotQueue q(
        {mediaUrl("a"), QUrl(QStringLiteral("https://x.test/v"))}, 1);
    q.describe(QUrl(QStringLiteral("https://x.test/v")), QStringLiteral("T"),
               1000, QUrl());
    owl::library::playlist::SnapshotQueue r({}, -1);
    r.restore(q.snapshot());
    QCOMPARE(r.count(), 2);
    QCOMPARE(r.currentIndex(), 1);
    QCOMPARE(r.name(1), QStringLiteral("T"));
    QVERIFY(r.snapshot().playlist.empty());
  }

  void itIsOnlyToPlay() {
    owl::library::playlist::SnapshotQueue q({mediaUrl("a"), mediaUrl("b")}, 0);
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
    owl::library::playlist::SnapshotQueue q(
        {QUrl::fromLocalFile(QStringLiteral("/m/S/ep1.mp4"))}, 0);
    QCOMPARE(q.relocate(QUrl::fromLocalFile(QStringLiteral("/m/S")),
                        QUrl::fromLocalFile(QStringLiteral("/m/T"))),
             1);
    QCOMPARE(q.source(0), QUrl::fromLocalFile(QStringLiteral("/m/T/ep1.mp4")));
    q.removeAt(QUrl::fromLocalFile(QStringLiteral("/m/T")));
    QCOMPARE(q.count(), 0);
    QCOMPARE(q.currentIndex(), -1);
  }

  // A tap on a fixed list sorted in the drawer (the user's request of
  // 2026-11-18): what plays is a copy of the order shown, at the tapped
  // entry, and next goes down the screen, not the list's own order.
  void inOrderStartsAtTheTappedEntryAndFollowsTheOrder() {
    owl::library::HistoryList history;
    history.record(mediaUrl("a.mp4"), {});
    history.record(mediaUrl("c.mp4"), {});
    history.record(mediaUrl("b.mp4"), {});  // Newest first: b, c, a.
    const QList<QUrl> order{mediaUrl("a.mp4"), mediaUrl("b.mp4"),
                            mediaUrl("c.mp4")};  // By name.
    std::unique_ptr<owl::library::playlist::SnapshotQueue> queue(
        owl::library::playlist::SnapshotQueue::inOrder(&history, 0,
                                                       order));  // b, tapped.
    QVERIFY(queue);
    QCOMPARE(queue->sources(), order);
    QCOMPARE(queue->currentIndex(), 1);
    QCOMPARE(queue->source(queue->nextIndex()), mediaUrl("c.mp4"));
    QCOMPARE(queue->source(queue->previousIndex()), mediaUrl("a.mp4"));
  }

  // A playlist plays itself (its order is its own), and an order that isn't
  // the whole list (stale, or a search's) is no order: none, and the
  // player plays the list as it is.
  void inOrderOnlyForAWholeOrderOfAFixedList() {
    owl::library::playlist::PlaylistModel playlist;
    playlist.append({mediaUrl("a.mp4"), mediaUrl("b.mp4")});
    QVERIFY(!owl::library::playlist::SnapshotQueue::inOrder(
        &playlist, 0, playlist.sources()));
    owl::library::HistoryList history;
    history.record(mediaUrl("a.mp4"), {});
    history.record(mediaUrl("b.mp4"), {});
    QVERIFY(!owl::library::playlist::SnapshotQueue::inOrder(
        &history, 0, {mediaUrl("b.mp4")}));
    QVERIFY(!owl::library::playlist::SnapshotQueue::inOrder(
        &history, 0, {mediaUrl("a.mp4"), mediaUrl("x.mp4")}));
    QVERIFY(!owl::library::playlist::SnapshotQueue::inOrder(&history, 5,
                                                            history.sources()));
  }
};

QTEST_MAIN(TestSnapshotQueue)
#include "tst_snapshotqueue.moc"
