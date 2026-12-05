// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>

#include "historylist.h"
#include "medialist.h"

namespace {

QUrl mediaUrl(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral("/m/") + QLatin1String(name));
}

}  // namespace

class TestHistoryList : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Every test starts with no saved state.
  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  }

  void newestFirstWithoutRepeats() {
    owl::library::HistoryList h;
    h.record(mediaUrl("a.mp4"), {});
    h.record(mediaUrl("b.mp4"), {});
    h.record(mediaUrl("a.mp4"), {});
    QCOMPARE(h.count(), 2);
    QCOMPARE(h.source(0), mediaUrl("a.mp4"));
    QCOMPARE(h.source(1), mediaUrl("b.mp4"));
  }

  // The same link (its query string and all) is one entry; its title stays
  // when it plays again without one.
  void aQueryStringIsTheSameLink() {
    owl::library::HistoryList h;
    const QUrl link(QStringLiteral("https://x.test/v.mp4?id=1&t=2"));
    h.record(link, QStringLiteral("rule34 1"));
    h.record(link, {});
    QCOMPARE(h.count(), 1);
    QCOMPARE(h.name(0), QStringLiteral("rule34 1"));
    QVERIFY(h.data(h.index(0), owl::library::MediaList::kIsLinkRole).toBool());
  }

  void dropsTheOldestPastTheLimit() {
    owl::library::HistoryList h;
    for (int i = 0; i <= owl::library::HistoryList::kLimit; ++i) {
      h.record(QUrl::fromLocalFile(QStringLiteral("/m/%1.mp4").arg(i)), {});
    }
    QCOMPARE(h.count(), owl::library::HistoryList::kLimit);
    QCOMPARE(h.indexOf(QUrl::fromLocalFile(QStringLiteral("/m/0.mp4"))), -1);
    QCOMPARE(h.source(0),
             QUrl::fromLocalFile(QStringLiteral("/m/%1.mp4")
                                     .arg(owl::library::HistoryList::kLimit)));
  }

  void followsRenamesAndRemovals() {
    owl::library::HistoryList h;
    h.record(QUrl::fromLocalFile(QStringLiteral("/m/Movies/a.mp4")), {});
    QCOMPARE(h.relocate(QUrl::fromLocalFile(QStringLiteral("/m/Movies")),
                        QUrl::fromLocalFile(QStringLiteral("/m/Films"))),
             1);
    QCOMPARE(h.source(0),
             QUrl::fromLocalFile(QStringLiteral("/m/Films/a.mp4")));
    h.removeAt(QUrl::fromLocalFile(QStringLiteral("/m/Films")));
    QCOMPARE(h.count(), 0);
  }

  void savesAndReadsBack() {
    {
      owl::library::HistoryList h;
      QVERIFY(!h.hadFile());
      h.record(mediaUrl("a.mp4"), {});
      h.record(QUrl(QStringLiteral("https://x.test/v")), QStringLiteral("T"));
      h.flush();
    }
    owl::library::HistoryList again;
    QVERIFY(again.hadFile());
    QCOMPARE(again.count(), 2);
    QCOMPARE(again.name(0), QStringLiteral("T"));
    QCOMPARE(again.source(1), mediaUrl("a.mp4"));
  }

  void clearEmptiesIt() {
    owl::library::HistoryList h;
    h.record(mediaUrl("a.mp4"), {});
    h.clear();
    QCOMPARE(h.count(), 0);
  }

  // What the drawer's header offers for it, and its name.
  void itIsTheHistory() {
    owl::library::HistoryList h;
    QVERIFY(!h.reorderable());
    QVERIFY(h.clearable());
    QVERIFY(!h.addable());
    QCOMPARE(h.title(), QStringLiteral("History"));
  }

  void describeNamesALink() {
    owl::library::HistoryList h;
    const QUrl page(QStringLiteral("https://www.youtube.com/watch?v=x"));
    h.record(page, {});
    h.describe(page, QStringLiteral("A talk"), 600'000, QUrl());
    QCOMPARE(h.name(0), QStringLiteral("A talk"));
    QCOMPARE(
        h.data(h.index(0), owl::library::MediaList::kDurationRole).toLongLong(),
        600'000);
  }

  // The migration seeds it once, only while it is empty.
  void seedsOnlyWhenEmpty() {
    owl::library::HistoryList h;
    h.seed(
        {owl::library::SavedSeen{.source = "file:///m/a.mp4", .seen_at = 5},
         owl::library::SavedSeen{.source = "https://x.test/v", .title = "T"}});
    QCOMPARE(h.count(), 2);
    QCOMPARE(h.name(1), QStringLiteral("T"));
    h.seed({owl::library::SavedSeen{.source = "file:///m/z.mp4"}});
    QCOMPARE(h.count(), 2);
  }

  void removeTakesOneRow() {
    owl::library::HistoryList h;
    h.record(mediaUrl("a.mp4"), {});
    h.record(mediaUrl("b.mp4"), {});
    h.remove(0);
    QCOMPARE(h.count(), 1);
    QCOMPARE(h.source(0), mediaUrl("a.mp4"));
  }
};

QTEST_MAIN(TestHistoryList)
#include "tst_historylist.moc"
