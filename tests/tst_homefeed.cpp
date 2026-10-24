// SPDX-License-Identifier: BSD-3-Clause

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QTime>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include "homefeed.h"
#include "mediaindex.h"
#include "playlistlibrary.h"
#include "playlistmodel.h"
#include "positionbook.h"

namespace {

// The tests' "now": noon on 2026-10-23, local time.
QDateTime noon() { return {QDate(2026, 10, 23), QTime(12, 0)}; }

// A file of size bytes at path (its folders made), modified at modified.
void writeFile(const QString& path, const QDateTime& modified, int size = 1) {
  QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  QCOMPARE(file.write(QByteArray(size, 'x')), size);
  // Written before the time is set, or the write would set it again.
  QVERIFY(file.flush());
  QVERIFY(file.setFileTime(modified, QFileDevice::FileModificationTime));
}

QStringList values(const QVariantList& items, const char* key) {
  QStringList found;
  for (const QVariant& item : items) {
    found.append(item.toMap().value(QLatin1String(key)).toString());
  }
  return found;
}

QList<bool> flags(const QVariantList& items, const char* key) {
  QList<bool> found;
  for (const QVariant& item : items) {
    found.append(item.toMap().value(QLatin1String(key)).toBool());
  }
  return found;
}

// A feed over a folder of media, its positions and its playlists, with
// noon() as now; walked once before the test looks.
struct Fixture {
  QTemporaryDir dir;
  MediaIndex index{{dir.path()}};
  PositionBook positions;
  PlaylistLibrary library;
  HomeFeed feed;

  Fixture() {
    feed.setNowForTesting(noon());
    feed.setIndex(&index);
    feed.setPositions(&positions);
    feed.setLibrary(&library);
  }

  QString path(const char* name) const {
    return QFileInfo(dir.path()).absoluteFilePath() + QLatin1Char('/') +
           QLatin1String(name);
  }
  QUrl url(const char* name) const { return QUrl::fromLocalFile(path(name)); }

  // refresh() and the walk it starts, over (feedChanged only comes when a
  // list changed).
  bool walk() {
    feed.refresh();
    return feed.scanning() &&
           QTest::qWaitFor([this] { return !feed.scanning(); }, 10000);
  }
};

}  // namespace

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
class TestHomeFeed : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  }

  void subtitlesSayTodayYesterdayOrTheDate() {
    Fixture f;
    writeFile(f.path("today.mp4"), noon().addSecs(-3600));
    writeFile(f.path("yesterday.mp4"), noon().addDays(-1));
    writeFile(f.path("before.mp4"), noon().addDays(-2));
    QVERIFY(f.walk());
    const QVariantList recent = f.feed.recentlyAdded();
    QCOMPARE(values(recent, "name"),
             QStringList({QStringLiteral("today.mp4"),
                          QStringLiteral("yesterday.mp4"),
                          QStringLiteral("before.mp4")}));
    QCOMPARE(values(recent, "subtitle"),
             QStringList({QStringLiteral("Today"), QStringLiteral("Yesterday"),
                          QStringLiteral("Oct 21")}));
    QCOMPARE(recent.at(0).toMap().value(QStringLiteral("source")).toUrl(),
             f.url("today.mp4"));
    QCOMPARE(recent.at(0).toMap().value(QStringLiteral("kind")).toString(),
             QStringLiteral("video"));
    QCOMPARE(recent.at(0).toMap().value(QStringLiteral("ext")).toString(),
             QStringLiteral("mp4"));
    QCOMPARE(recent.at(0).toMap().value(QStringLiteral("progress")).toReal(),
             -1.0);
    // No length known (no ThumbService here): the file type.
    QCOMPARE(recent.at(0).toMap().value(QStringLiteral("chip")).toString(),
             QStringLiteral("MP4"));
  }

  void dayTextNamesTheDayInEnglish() {
    const QDate today(2026, 10, 23);
    QCOMPARE(HomeFeed::dayText(today, today), QStringLiteral("Today"));
    QCOMPARE(HomeFeed::dayText(today.addDays(-1), today),
             QStringLiteral("Yesterday"));
    QCOMPARE(HomeFeed::dayText(QDate(2026, 1, 5), today),
             QStringLiteral("Jan 5"));
    // Another year says which.
    QCOMPARE(HomeFeed::dayText(QDate(2025, 12, 31), today),
             QStringLiteral("Dec 31, 2025"));
  }

  void continueWatchingSaysTimeLeft() {
    Fixture f;
    f.positions.note(PositionBook::keyOf(f.url("a.mp4")), 61'000, 300'000);
    f.feed.refresh();
    const QVariantList watching = f.feed.continueWatching();
    QCOMPARE(watching.size(), 1);
    const QVariantMap item = watching.at(0).toMap();
    QCOMPARE(item.value(QStringLiteral("name")).toString(),
             QStringLiteral("a.mp4"));
    QCOMPARE(item.value(QStringLiteral("subtitle")).toString(),
             QStringLiteral("03:59 left"));
    QCOMPARE(item.value(QStringLiteral("durationMs")).toLongLong(), 300'000);
    QCOMPARE(item.value(QStringLiteral("chip")).toString(),
             QStringLiteral("05:00"));
    QVERIFY(qAbs(item.value(QStringLiteral("progress")).toReal() -
                 61.0 / 300.0) < 1e-6);
    QVERIFY(!item.value(QStringLiteral("isNew")).toBool());
  }

  void clockGrowsHoursPastAnHour() {
    QCOMPARE(HomeFeed::clock(239'000), QStringLiteral("03:59"));
    QCOMPARE(HomeFeed::clock(3'723'000), QStringLiteral("1:02:03"));
    QCOMPARE(HomeFeed::clock(0), QStringLiteral("00:00"));
  }

  void sizesAndSummariesAsTheDesign() {
    QCOMPARE(HomeFeed::sizeText(0), QStringLiteral("0 KB"));
    QCOMPARE(HomeFeed::sizeText(223'506), QStringLiteral("219 KB"));
    QCOMPARE(HomeFeed::sizeText(qint64{640} * 1024 * 1024),
             QStringLiteral("640 MB"));
    QCOMPARE(HomeFeed::sizeText(qint64{1434} * 1024 * 1024),
             QStringLiteral("1.4 GB"));
    const HomeFeed feed;
    QCOMPARE(feed.playlistSummary(1, -1), QStringLiteral("1 item"));
    QCOMPARE(feed.playlistSummary(3, 724'000),
             QStringLiteral("3 items · 12:04"));
    QCOMPARE(feed.playlistSummary(0, 0), QStringLiteral("0 items"));
  }

  void aLinkTakesItsPlaylistTitle() {
    Fixture f;
    const QUrl page(QStringLiteral("https://example.com/watch?v=1"));
    f.library.at(0)->append({page});
    f.library.at(0)->describe(page, QStringLiteral("A talk"), 600'000);
    f.positions.note(PositionBook::keyOf(page), 60'000, 600'000);
    f.feed.refresh();
    const QVariantMap item = f.feed.continueWatching().at(0).toMap();
    QCOMPARE(item.value(QStringLiteral("name")).toString(),
             QStringLiteral("A talk"));
    QCOMPARE(item.value(QStringLiteral("kind")).toString(),
             QStringLiteral("link"));
  }

  void onlyTheTwoNewestAreNew() {
    Fixture f;
    for (int i = 0; i < 5; ++i) {
      writeFile(f.path(qPrintable(QStringLiteral("v%1.mp4").arg(i))),
                noon().addSecs(-60 * (i + 1)));
    }
    QVERIFY(f.walk());
    QCOMPARE(flags(f.feed.recentlyAdded(), "isNew"),
             QList<bool>({true, true, false, false, false}));
  }

  void recentlyAddedStopsAtTwenty() {
    Fixture f;
    for (int i = 0; i < 25; ++i) {
      writeFile(f.path(qPrintable(QStringLiteral("v%1.mp4").arg(i))),
                noon().addSecs(-60 * (i + 1)));
    }
    QVERIFY(f.walk());
    QCOMPARE(f.feed.recentlyAdded().size(), 20);
  }

  void recommendedSkipsWhatHasAPosition() {
    Fixture f;
    // A series: ep2 is being watched, so ep3 and ep10 come first (next in
    // name order), then the rest of the folder, then seen.mp4's folder.
    writeFile(f.path("show/ep1.mp4"), noon().addDays(-10));
    writeFile(f.path("show/ep2.mp4"), noon().addDays(-10));
    writeFile(f.path("show/ep3.mp4"), noon().addDays(-10));
    writeFile(f.path("show/ep10.mp4"), noon().addDays(-10));
    writeFile(f.path("new.mp4"), noon().addDays(-1));
    writeFile(f.path("seen.mp4"), noon());
    // ep2 noted last, so its folder comes first.
    qint64 clock = 100;
    f.positions.setClockForTesting([&clock] { return clock; });
    f.positions.note(PositionBook::keyOf(f.url("seen.mp4")), 60'000, 600'000);
    clock = 200;
    f.positions.note(PositionBook::keyOf(f.url("show/ep2.mp4")), 60'000,
                     600'000);
    QVERIFY(f.walk());
    QCOMPARE(
        values(f.feed.recommended(), "name"),
        QStringList({QStringLiteral("ep3.mp4"), QStringLiteral("ep10.mp4"),
                     QStringLiteral("ep1.mp4"), QStringLiteral("new.mp4")}));
    QCOMPARE(values(f.feed.recommended(), "subtitle").first(),
             QStringLiteral("show"));
  }

  void recommendedStopsAtEight() {
    Fixture f;
    for (int i = 0; i < 12; ++i) {
      writeFile(f.path(qPrintable(QStringLiteral("v%1.mp4").arg(i))),
                noon().addSecs(-60 * (i + 1)));
    }
    QVERIFY(f.walk());
    QCOMPARE(f.feed.recommended().size(), 8);
  }

  void foldersCountSizeAndNew() {
    Fixture f;
    writeFile(f.path("fresh/a.mp4"), noon().addDays(-2), 10);
    writeFile(f.path("fresh/b.mp4"), noon().addDays(-40), 5);
    writeFile(f.path("old/c.mp4"), noon().addDays(-30), 7);
    // Recent, but seen: not new.
    writeFile(f.path("seen/d.mp4"), noon().addDays(-1), 3);
    writeFile(f.path("seen/e.mp4"), noon().addDays(-50), 3);
    f.positions.note(PositionBook::keyOf(f.url("seen/d.mp4")), 60'000, 600'000);
    QVERIFY(f.walk());
    const QVariantList folders = f.feed.folders();
    // The folder with the newest file first.
    QCOMPARE(values(folders, "name"),
             QStringList({QStringLiteral("seen"), QStringLiteral("fresh"),
                          QStringLiteral("old")}));
    QCOMPARE(flags(folders, "isNew"), QList<bool>({false, true, false}));
    const QVariantMap fresh = folders.at(1).toMap();
    QCOMPARE(fresh.value(QStringLiteral("count")).toInt(), 2);
    QCOMPARE(fresh.value(QStringLiteral("sizeBytes")).toLongLong(), 15);
    QCOMPARE(fresh.value(QStringLiteral("url")).toUrl(), f.url("fresh"));
    QCOMPARE(fresh.value(QStringLiteral("summary")).toString(),
             QStringLiteral("2 files · 1 KB"));
    QCOMPARE(folders.at(2).toMap().value(QStringLiteral("summary")).toString(),
             QStringLiteral("1 file · 1 KB"));
  }

  void folderListsItsFilesNewestFirstWithTheDate() {
    Fixture f;
    writeFile(f.path("fresh/a.mp4"), noon().addDays(-2));
    writeFile(f.path("fresh/b.png"), noon());
    writeFile(f.path("other/c.mp4"), noon());
    QVERIFY(f.walk());
    const QVariantList files = f.feed.folder(f.url("fresh"));
    QCOMPARE(values(files, "name"),
             QStringList({QStringLiteral("b.png"), QStringLiteral("a.mp4")}));
    QCOMPARE(values(files, "subtitle"),
             QStringList({QStringLiteral("Today"), QStringLiteral("Oct 21")}));
    QCOMPARE(values(files, "kind").first(), QStringLiteral("image"));
  }

  void searchFindsAcrossIndexAndPlaylistsOnce() {
    Fixture f;
    writeFile(f.path("Alpha.mp4"), noon());
    writeFile(f.path("beta.mp4"), noon());
    QVERIFY(f.walk());
    const QUrl page(QStringLiteral("https://example.com/watch?v=2"));
    f.library.at(0)->append(
        {f.url("Alpha.mp4"), page,
         QUrl::fromLocalFile(QStringLiteral("/m/alps.mkv"))});
    f.library.at(0)->describe(page, QStringLiteral("ALPINE talk"), 1000);
    // In the index and in the playlist: once; case doesn't matter.
    QCOMPARE(
        values(f.feed.search(QStringLiteral("alp")), "name"),
        QStringList({QStringLiteral("Alpha.mp4"), QStringLiteral("ALPINE talk"),
                     QStringLiteral("alps.mkv")}));
    // Blank, as the search opens: everything, each source once.
    QCOMPARE(f.feed.search(QStringLiteral("  ")).size(), 4);
    QVERIFY(f.feed.search(QStringLiteral("zzz")).isEmpty());
  }

  void emptyIndexGivesEmptyListsNotNulls() {
    QTemporaryDir dir;
    MediaIndex index({dir.filePath(QStringLiteral("missing"))});
    PositionBook positions;
    PlaylistLibrary library;
    HomeFeed feed;
    feed.setIndex(&index);
    feed.setPositions(&positions);
    feed.setLibrary(&library);
    QSignalSpy changed(&feed, &HomeFeed::feedChanged);
    feed.refresh();
    QVERIFY(feed.scanning());
    QTRY_VERIFY(!feed.scanning());
    // Empty before and after: nothing to tell QML.
    QCOMPARE(changed.count(), 0);
    QVERIFY(feed.continueWatching().isEmpty());
    QVERIFY(feed.recentlyAdded().isEmpty());
    QVERIFY(feed.recommended().isEmpty());
    QVERIFY(feed.folders().isEmpty());
    // Through the meta-object too, as QML reads them: lists, not nulls.
    QCOMPARE(feed.property("folders").typeId(), QMetaType::QVariantList);

    // Nothing set at all: still lists.
    HomeFeed bare;
    bare.setIndex(nullptr);
    bare.refresh();
    QVERIFY(bare.recentlyAdded().isEmpty());
    QVERIFY(bare.search(QStringLiteral("a")).isEmpty());
  }

  // No "All files access" yet: the walk finds nothing, and the one after
  // the user grants it mustn't wait 30 s.
  void anEmptyWalkDoesNotHoldTheNextBack() {
    Fixture f;
    QVERIFY(f.walk());
    writeFile(f.path("a.mp4"), noon());
    QVERIFY(f.walk());
    QCOMPARE(f.feed.recentlyAdded().size(), 1);
  }

  void activeRefreshesAsItOpens() {
    Fixture f;
    writeFile(f.path("a.mp4"), noon());
    QSignalSpy active(&f.feed, &HomeFeed::activeChanged);
    f.feed.setActive(true);
    QCOMPARE(active.count(), 1);
    QVERIFY(f.feed.scanning());
    QTRY_VERIFY(!f.feed.scanning());
    QCOMPARE(f.feed.recentlyAdded().size(), 1);
    f.feed.setActive(true);  // The same: no second word.
    QCOMPARE(active.count(), 1);
  }

  void refreshWalksAtMostEveryThirtySeconds() {
    Fixture f;
    writeFile(f.path("a.mp4"), noon());
    QVERIFY(f.walk());
    f.feed.refresh();
    QVERIFY(!f.feed.scanning());  // 0 s after: only the lists again.
    f.feed.setNowForTesting(noon().addSecs(29));
    f.feed.refresh();
    QVERIFY(!f.feed.scanning());
    f.feed.setNowForTesting(noon().addSecs(30));
    f.feed.refresh();
    QVERIFY(f.feed.scanning());
    QTRY_VERIFY(!f.feed.scanning());
  }
};

QTEST_MAIN(TestHomeFeed)
#include "tst_homefeed.moc"
