// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>

#include "medialist.h"
#include "onlinelist.h"

class TestOnlineList : public QObject {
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

  void keepsOnlyLinks() {
    owl::library::OnlineList o;
    o.record(QUrl::fromLocalFile(QStringLiteral("/m/a.mp4")), {});
    o.record(QUrl(QStringLiteral("content://p/document/1")), {});
    o.record(QUrl(QStringLiteral("https://x.test/v.mp4")),
             QStringLiteral("rule34 7"));
    QCOMPARE(o.count(), 1);
    QCOMPARE(o.name(0), QStringLiteral("rule34 7"));
  }

  void hasNoLimit() {
    owl::library::OnlineList o;
    for (int i = 0; i < 600; ++i) {
      o.record(QUrl(QStringLiteral("https://x.test/%1").arg(i)), {});
    }
    QCOMPARE(o.count(), 600);
    QCOMPARE(o.source(0), QUrl(QStringLiteral("https://x.test/599")));
  }

  void newestFirstWithoutRepeats() {
    owl::library::OnlineList o;
    const QUrl a(QStringLiteral("https://x.test/a?id=1&t=2"));
    o.record(a, QStringLiteral("A"));
    o.record(QUrl(QStringLiteral("https://x.test/b")), {});
    o.record(a, {});
    QCOMPARE(o.count(), 2);
    QCOMPARE(o.source(0), a);
    QCOMPARE(o.name(0), QStringLiteral("A"));
  }

  // Only its item menu takes a link out.
  void clearDoesNothing() {
    owl::library::OnlineList o;
    o.record(QUrl(QStringLiteral("https://x.test/v")), {});
    o.clear();
    QCOMPARE(o.count(), 1);
    o.remove(0);
    QCOMPARE(o.count(), 0);
  }

  void describeNamesALink() {
    owl::library::OnlineList o;
    const QUrl page(QStringLiteral("https://www.youtube.com/watch?v=x"));
    o.record(page, {});
    o.describe(page, QStringLiteral("A talk"), 600'000, QUrl());
    QCOMPARE(o.name(0), QStringLiteral("A talk"));
    QCOMPARE(
        o.data(o.index(0), owl::library::MediaList::kDurationRole).toLongLong(),
        600'000);
    QVERIFY(o.data(o.index(0), owl::library::MediaList::kIsLinkRole).toBool());
  }

  void savesAndReadsBack() {
    {
      owl::library::OnlineList o;
      QVERIFY(!o.hadFile());
      o.record(QUrl(QStringLiteral("https://x.test/v")), QStringLiteral("T"));
      o.flush();
    }
    owl::library::OnlineList again;
    QVERIFY(again.hadFile());
    QCOMPARE(again.count(), 1);
    QCOMPARE(again.name(0), QStringLiteral("T"));
  }

  void itIsTheOnlineList() {
    owl::library::OnlineList o;
    QVERIFY(!o.reorderable());
    QVERIFY(!o.clearable());
    QVERIFY(!o.addable());
    QCOMPARE(o.title(), QStringLiteral("Online"));
  }

  void seedsOnlyWhenEmpty() {
    owl::library::OnlineList o;
    o.seed(
        {owl::library::SavedSeen{.source = "https://x.test/v", .title = "T"}});
    QCOMPARE(o.count(), 1);
    o.seed({owl::library::SavedSeen{.source = "https://x.test/w"}});
    QCOMPARE(o.count(), 1);
  }
};

QTEST_MAIN(TestOnlineList)
#include "tst_onlinelist.moc"
