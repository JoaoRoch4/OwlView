// SPDX-License-Identifier: BSD-3-Clause

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QTime>
#include <QUrl>
#include <functional>
#include <type_traits>
#include <utility>

#include "homefeed.h"
#include "mediadb.h"
#include "mediaindex.h"
#include "medialists.h"
#include "playlistlibrary.h"
#include "playlistmodel.h"
#include "positionbook.h"
#include "searchquery.h"
#include "stubs/thumbservice_stub.h"
#include "thumbservice.h"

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

// One field of each item: pluck(items, &HomeItem::name).
template <typename T, typename Field>
auto pluck(const QList<T>& items, Field field) {
  QList<std::remove_cvref_t<std::invoke_result_t<Field, const T&>>> found;
  for (const T& item : items) found.append(std::invoke(field, item));
  return found;
}

// The names searchResults shows, in order.
QStringList shownNames(const owl::library::home::HomeFeed& feed) {
  const owl::library::home::HomeStream* stream = feed.searchResults();
  QStringList found;
  for (int row = 0; row < stream->rowCount({}); ++row) {
    found.append(stream
                     ->data(stream->index(row),
                            owl::library::home::HomeStream::kItemRole)
                     .value<owl::library::home::HomeItem>()
                     .name);
  }
  return found;
}

// A general tag, as a post's.
QList<owl::library::post::PostTag> tagged(const char* name) {
  return {owl::library::post::PostTag{QString(), QLatin1String(name)}};
}

// A feed over a folder of media, its positions and its playlists, with
// noon() as now; walked once before the test looks.
struct Fixture {
  QTemporaryDir dir;
  owl::library::database::MediaIndex index{{dir.path()}};
  owl::library::home::PositionBook positions;
  owl::library::playlist::PlaylistLibrary library;
  owl::library::MediaLists lists;
  owl::library::home::HomeFeed feed;

  Fixture() {
    // As Main.qml makes it: its library set, then completed.
    lists.classBegin();
    lists.setLibrary(&library);
    lists.componentComplete();
    feed.setNowForTesting(noon());
    feed.setIndex(&index);
    feed.setPositions(&positions);
    feed.setLists(&lists);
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
    // The sort and view of an earlier test (or run) would order these.
    QSettings().remove(QStringLiteral("home"));
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    owl::media::thumbs::thumbFacts().clear();
  }

  void subtitlesSayTodayYesterdayOrTheDate() {
    Fixture f;
    writeFile(f.path("today.mp4"), noon().addSecs(-3600));
    writeFile(f.path("yesterday.mp4"), noon().addDays(-1));
    writeFile(f.path("before.mp4"), noon().addDays(-2));
    QVERIFY(f.walk());
    const QList<owl::library::home::HomeItem> recent = f.feed.recentlyAdded();
    QCOMPARE(pluck(recent, &owl::library::home::HomeItem::name),
             QStringList({QStringLiteral("today.mp4"),
                          QStringLiteral("yesterday.mp4"),
                          QStringLiteral("before.mp4")}));
    QCOMPARE(pluck(recent, &owl::library::home::HomeItem::subtitle),
             QStringList({QStringLiteral("Today"), QStringLiteral("Yesterday"),
                          QStringLiteral("Oct 21")}));
    QCOMPARE(recent.at(0).source, f.url("today.mp4"));
    QCOMPARE(recent.at(0).kind, owl::media::formats::ItemKind::Video);
    QCOMPARE(recent.at(0).ext, QStringLiteral("mp4"));
    QCOMPARE(recent.at(0).progress, -1.0);
    // No length known (no ThumbService here): nothing over the picture.
    QCOMPARE(recent.at(0).chip, QString());
  }

  void dayTextNamesTheDayInEnglish() {
    const QDate today(2026, 10, 23);
    QCOMPARE(owl::library::home::HomeFeed::dayText(today, today),
             QStringLiteral("Today"));
    QCOMPARE(owl::library::home::HomeFeed::dayText(today.addDays(-1), today),
             QStringLiteral("Yesterday"));
    QCOMPARE(owl::library::home::HomeFeed::dayText(QDate(2026, 1, 5), today),
             QStringLiteral("Jan 5"));
    // Another year says which.
    QCOMPARE(owl::library::home::HomeFeed::dayText(QDate(2025, 12, 31), today),
             QStringLiteral("Dec 31, 2025"));
  }

  void continueWatchingSaysTimeLeft() {
    Fixture f;
    f.positions.note(owl::library::home::PositionBook::keyOf(f.url("a.mp4")),
                     61'000, 300'000);
    f.feed.refresh();
    const QList<owl::library::home::HomeItem> watching =
        f.feed.continueWatching();
    QCOMPARE(watching.size(), 1);
    const owl::library::home::HomeItem& item = watching.at(0);
    QCOMPARE(item.name, QStringLiteral("a.mp4"));
    QCOMPARE(item.subtitle, QStringLiteral("03:59 left"));
    QCOMPARE(item.duration_ms, 300'000);
    QCOMPARE(item.chip, QStringLiteral("05:00"));
    QVERIFY(qAbs(item.progress - 61.0 / 300.0) < 1e-6);
    QVERIFY(!item.is_new);
  }

  void clockGrowsHoursPastAnHour() {
    QCOMPARE(owl::library::home::HomeFeed::clock(239'000),
             QStringLiteral("03:59"));
    QCOMPARE(owl::library::home::HomeFeed::clock(3'723'000),
             QStringLiteral("1:02:03"));
    QCOMPARE(owl::library::home::HomeFeed::clock(0), QStringLiteral("00:00"));
  }

  void sizesAndSummariesAsTheDesign() {
    QCOMPARE(owl::library::home::HomeFeed::sizeText(0), QStringLiteral("0 KB"));
    QCOMPARE(owl::library::home::HomeFeed::sizeText(223'506),
             QStringLiteral("219 KB"));
    QCOMPARE(owl::library::home::HomeFeed::sizeText(qint64{640} * 1024 * 1024),
             QStringLiteral("640 MB"));
    QCOMPARE(owl::library::home::HomeFeed::sizeText(qint64{1434} * 1024 * 1024),
             QStringLiteral("1.4 GB"));
    const owl::library::home::HomeFeed feed;
    QCOMPARE(feed.playlistSummary(1, -1), QStringLiteral("1 item"));
    QCOMPARE(feed.playlistSummary(3, 724'000),
             QStringLiteral("3 items · 12:04"));
    QCOMPARE(feed.playlistSummary(0, 0), QStringLiteral("0 items"));
  }

  void aLinkTakesItsPlaylistTitle() {
    Fixture f;
    const QUrl page(QStringLiteral("https://example.com/watch?v=1"));
    f.library.at(0)->append({page});
    f.library.at(0)->describe(page, QStringLiteral("A talk"), 600'000, QUrl());
    f.positions.note(owl::library::home::PositionBook::keyOf(page), 60'000,
                     600'000);
    f.feed.refresh();
    const owl::library::home::HomeItem item = f.feed.continueWatching().at(0);
    QCOMPARE(item.name, QStringLiteral("A talk"));
    QCOMPARE(item.kind, owl::media::formats::ItemKind::Link);
  }

  void onlyTheTwoNewestAreNew() {
    Fixture f;
    for (int i = 0; i < 5; ++i) {
      writeFile(f.path(qPrintable(QStringLiteral("v%1.mp4").arg(i))),
                noon().addSecs(-60 * (i + 1)));
    }
    QVERIFY(f.walk());
    QCOMPARE(
        pluck(f.feed.recentlyAdded(), &owl::library::home::HomeItem::is_new),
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
    f.positions.note(owl::library::home::PositionBook::keyOf(f.url("seen.mp4")),
                     60'000, 600'000);
    clock = 200;
    f.positions.note(
        owl::library::home::PositionBook::keyOf(f.url("show/ep2.mp4")), 60'000,
        600'000);
    QVERIFY(f.walk());
    QCOMPARE(
        pluck(f.feed.recommended(), &owl::library::home::HomeItem::name),
        QStringList({QStringLiteral("ep3.mp4"), QStringLiteral("ep10.mp4"),
                     QStringLiteral("ep1.mp4"), QStringLiteral("new.mp4")}));
    QCOMPARE(
        pluck(f.feed.recommended(), &owl::library::home::HomeItem::subtitle)
            .first(),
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
    // Its stream (the masonry's) holds the same eight, all on its first page.
    QCOMPARE(f.feed.recommendedStream()->total(), 8);
    QCOMPARE(f.feed.recommendedStream()->rowCount({}), 8);
  }

  void foldersCountSizeAndNew() {
    Fixture f;
    writeFile(f.path("fresh/a.mp4"), noon().addDays(-2), 10);
    writeFile(f.path("fresh/b.mp4"), noon().addDays(-40), 5);
    writeFile(f.path("old/c.mp4"), noon().addDays(-30), 7);
    // Recent, but seen: not new.
    writeFile(f.path("seen/d.mp4"), noon().addDays(-1), 3);
    writeFile(f.path("seen/e.mp4"), noon().addDays(-50), 3);
    f.positions.note(
        owl::library::home::PositionBook::keyOf(f.url("seen/d.mp4")), 60'000,
        600'000);
    QVERIFY(f.walk());
    const QList<owl::library::home::HomeFolder> folders = f.feed.folders();
    // The folder with the newest file first.
    QCOMPARE(pluck(folders, &owl::library::home::HomeFolder::name),
             QStringList({QStringLiteral("seen"), QStringLiteral("fresh"),
                          QStringLiteral("old")}));
    QCOMPARE(pluck(folders, &owl::library::home::HomeFolder::is_new),
             QList<bool>({false, true, false}));
    const owl::library::home::HomeFolder& fresh = folders.at(1);
    QCOMPARE(fresh.count, 2);
    QCOMPARE(fresh.size_bytes, 15);
    QCOMPARE(fresh.url, f.url("fresh"));
    QCOMPARE(fresh.summary, QStringLiteral("2 files · 1 KB"));
    QCOMPARE(folders.at(2).summary, QStringLiteral("1 file · 1 KB"));
  }

  void folderListsItsFilesNewestFirstWithTheDate() {
    Fixture f;
    writeFile(f.path("fresh/a.mp4"), noon().addDays(-2));
    writeFile(f.path("fresh/b.png"), noon());
    writeFile(f.path("other/c.mp4"), noon());
    QVERIFY(f.walk());
    const QList<owl::library::home::HomeItem> files =
        f.feed.folder(f.url("fresh"));
    QCOMPARE(pluck(files, &owl::library::home::HomeItem::name),
             QStringList({QStringLiteral("b.png"), QStringLiteral("a.mp4")}));
    QCOMPARE(pluck(files, &owl::library::home::HomeItem::subtitle),
             QStringList({QStringLiteral("Today"), QStringLiteral("Oct 21")}));
    QCOMPARE(pluck(files, &owl::library::home::HomeItem::kind).first(),
             owl::media::formats::ItemKind::Image);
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
    f.library.at(0)->describe(page, QStringLiteral("ALPINE talk"), 1000,
                              QUrl());
    // In the index and in the playlist: once; case doesn't matter.
    QCOMPARE(
        pluck(f.feed.search(QStringLiteral("alp")),
              &owl::library::home::HomeItem::name),
        QStringList({QStringLiteral("Alpha.mp4"), QStringLiteral("ALPINE talk"),
                     QStringLiteral("alps.mkv")}));
    // Blank, as the search opens: everything, each source once.
    QCOMPARE(f.feed.search(QStringLiteral("  ")).size(), 4);
    QVERIFY(f.feed.search(QStringLiteral("zzz")).isEmpty());
  }

  // The search through the database (2026-12-08): a medium found by a tag,
  // which its name doesn't hold. The database is made before the feed, and
  // goes after it (main()'s order).
  void searchFindsByTag() {
    QTemporaryDir data;
    owl::library::database::MediaDb db(data.path() +
                                       QStringLiteral("/media.db"));
    Fixture f;
    writeFile(f.path("pic.png"), noon());
    writeFile(f.path("other.png"), noon());
    QVERIFY(f.walk());
    QVERIFY(db.putFileTags(f.path("pic.png"), 1, tagged("blonde")));
    f.feed.searchFor(QStringLiteral("blonde"));
    QTRY_COMPARE(shownNames(f.feed), QStringList({QStringLiteral("pic.png")}));
    QCOMPARE(f.feed.titleMatches(), 0);
  }

  // The title's group first (the user: "primeiro procura por título depois
  // tags"), even when the tags' is newer.
  void titleBeforeTags() {
    QTemporaryDir data;
    owl::library::database::MediaDb db(data.path() +
                                       QStringLiteral("/media.db"));
    Fixture f;
    writeFile(f.path("blonde_girl.mp4"), noon().addDays(-2));
    writeFile(f.path("x.mp4"), noon());
    QVERIFY(f.walk());
    QVERIFY(db.putFileTags(f.path("x.mp4"), 1, tagged("blonde")));
    f.feed.searchFor(QStringLiteral("blonde"));
    QTRY_COMPARE(shownNames(f.feed),
                 QStringList({QStringLiteral("blonde_girl.mp4"),
                              QStringLiteral("x.mp4")}));
    QCOMPARE(f.feed.titleMatches(), 1);
  }

  // Typed fast: only the last search's answer shows.
  void staleSearchIsDropped() {
    QTemporaryDir data;
    owl::library::database::MediaDb db(data.path() +
                                       QStringLiteral("/media.db"));
    Fixture f;
    writeFile(f.path("a.png"), noon());
    writeFile(f.path("b.png"), noon());
    QVERIFY(f.walk());
    QVERIFY(db.putFileTags(f.path("a.png"), 1, tagged("blonde")));
    QVERIFY(db.putFileTags(f.path("b.png"), 1, tagged("red")));
    f.feed.searchFor(QStringLiteral("blonde"));
    f.feed.searchFor(QStringLiteral("red"));
    QTRY_COMPARE(shownNames(f.feed), QStringList({QStringLiteral("b.png")}));
    // Had the first answer come later, it would show now.
    QTest::qWait(200);
    QCOMPARE(shownNames(f.feed), QStringList({QStringLiteral("b.png")}));
  }

  // Exclusions alone look for nothing: every medium stays but those they
  // exclude, by a tag once the database answers (the user, 2026-12-18: "o
  // - deve ocultar tudo").
  void onlyExclusionsKeepTheRest() {
    QTemporaryDir data;
    owl::library::database::MediaDb db(data.path() +
                                       QStringLiteral("/media.db"));
    Fixture f;
    writeFile(f.path("a.png"), noon());
    writeFile(f.path("b.png"), noon().addDays(-1));
    QVERIFY(f.walk());
    QVERIFY(db.putFileTags(f.path("a.png"), 1, tagged("blonde")));
    f.feed.searchFor(QStringLiteral("-blonde"));
    QCOMPARE(shownNames(f.feed),
             QStringList({QStringLiteral("a.png"), QStringLiteral("b.png")}));
    QCOMPARE(f.feed.titleMatches(), 0);
    QTRY_COMPARE(shownNames(f.feed), QStringList({QStringLiteral("b.png")}));
    QCOMPARE(f.feed.searchResults()->total(), 1);
    // And by the name, at once.
    f.feed.searchFor(QStringLiteral("-a.png"));
    QCOMPARE(shownNames(f.feed), QStringList({QStringLiteral("b.png")}));
  }

  // The literal search (SearchQuery::kLiteral): the bar's text as one
  // piece of the name, its `-` words still excluding.
  void literalLooksForTheWholeText() {
    QTemporaryDir data;
    owl::library::database::MediaDb db(data.path() +
                                       QStringLiteral("/media.db"));
    Fixture f;
    writeFile(f.path("red car.png"), noon());
    writeFile(f.path("car red.png"), noon().addDays(-1));
    writeFile(f.path("red car old.png"), noon().addDays(-2));
    QVERIFY(f.walk());
    f.feed.setMinTerms(owl::library::search::SearchQuery::kLiteral);
    QCOMPARE(f.feed.minTerms(), 0);
    f.feed.searchFor(QStringLiteral("red car -old"));
    QTRY_COMPARE(shownNames(f.feed),
                 QStringList({QStringLiteral("red car.png")}));
  }

  // Equals (the same group, the same terms met) in the sort menu's order,
  // sorted again at once when it changes.
  void sortMenuBreaksTies() {
    QTemporaryDir data;
    owl::library::database::MediaDb db(data.path() +
                                       QStringLiteral("/media.db"));
    Fixture f;
    writeFile(f.path("a.png"), noon());
    writeFile(f.path("b.png"), noon().addDays(-1));
    QVERIFY(f.walk());
    QVERIFY(db.putFileTags(f.path("a.png"), 1, tagged("blonde")));
    QVERIFY(db.putFileTags(f.path("b.png"), 1, tagged("blonde")));
    f.feed.sortBy(owl::library::home::HomeFeed::ByName, false);
    f.feed.searchFor(QStringLiteral("blonde"));
    QTRY_COMPARE(shownNames(f.feed), QStringList({QStringLiteral("b.png"),
                                                  QStringLiteral("a.png")}));
    f.feed.sortBy(owl::library::home::HomeFeed::ByName, true);
    QCOMPARE(shownNames(f.feed),
             QStringList({QStringLiteral("a.png"), QStringLiteral("b.png")}));
  }

  // The drawers' sort menu, on the home screen (2026-10-25): a folder's
  // files, the folders and the search, kept for the next run.
  void sortOrdersFilesFoldersAndSearch() {
    Fixture f;
    writeFile(f.path("v/ep10.mp4"), noon().addDays(-3), 30);
    writeFile(f.path("v/ep2.mp4"), noon().addDays(-1), 10);
    writeFile(f.path("v/Ep1.png"), noon().addDays(-2), 20);
    writeFile(f.path("a/x.mp4"), noon().addDays(-5), 100);
    QVERIFY(f.walk());
    const auto names = [&f] {
      return pluck(f.feed.folder(f.url("v")),
                   &owl::library::home::HomeItem::name);
    };
    // Newest first, as before the menu.
    QCOMPARE(names(),
             QStringList({QStringLiteral("ep2.mp4"), QStringLiteral("Ep1.png"),
                          QStringLiteral("ep10.mp4")}));
    QSignalSpy sorted(&f.feed, &owl::library::home::HomeFeed::sortChanged);
    f.feed.sortBy(owl::library::home::HomeFeed::ByName, true);
    QCOMPARE(sorted.count(), 1);
    QCOMPARE(names(),
             QStringList({QStringLiteral("Ep1.png"), QStringLiteral("ep2.mp4"),
                          QStringLiteral("ep10.mp4")}));
    f.feed.sortBy(owl::library::home::HomeFeed::BySize, false);
    QCOMPARE(names(),
             QStringList({QStringLiteral("ep10.mp4"), QStringLiteral("Ep1.png"),
                          QStringLiteral("ep2.mp4")}));
    QCOMPARE(pluck(f.feed.folders(), &owl::library::home::HomeFolder::name),
             QStringList({QStringLiteral("a"), QStringLiteral("v")}));
    // Videos before pictures (ItemKind's order).
    f.feed.sortBy(owl::library::home::HomeFeed::ByType, true);
    QCOMPARE(names().last(), QStringLiteral("Ep1.png"));
    // Oldest first: a link only a playlist holds has no date, so it is last.
    const QUrl page(QStringLiteral("https://example.com/watch?v=ep"));
    f.library.at(0)->append({page});
    f.library.at(0)->describe(page, QStringLiteral("ep live"), 1000, QUrl());
    f.feed.sortBy(owl::library::home::HomeFeed::ByDate, true);
    QCOMPARE(
        pluck(f.feed.search(QStringLiteral("ep")),
              &owl::library::home::HomeItem::name),
        QStringList({QStringLiteral("ep10.mp4"), QStringLiteral("Ep1.png"),
                     QStringLiteral("ep2.mp4"), QStringLiteral("ep live")}));
    // Kept: the next run opens in this order.
    owl::library::home::HomeFeed again;
    QCOMPARE(again.sortKey(), owl::library::home::HomeFeed::ByDate);
    QVERIFY(again.ascending());
  }

  // The endless lists (2026-10-25): For you's every medium, the folders, an
  // open folder's files and the search, each in the order asked.
  void streamsHoldEverythingInOrder() {
    Fixture f;
    writeFile(f.path("v/b.mp4"), noon().addDays(-1), 10);
    writeFile(f.path("v/a.mp4"), noon().addDays(-2), 20);
    writeFile(f.path("w/c.mp4"), noon().addDays(-3), 30);
    QVERIFY(f.walk());
    const auto names = [](const owl::library::home::HomeStream* stream) {
      QStringList found;
      for (int row = 0; row < stream->rowCount({}); ++row) {
        found.append(stream
                         ->data(stream->index(row),
                                owl::library::home::HomeStream::kItemRole)
                         .value<owl::library::home::HomeItem>()
                         .name);
      }
      return found;
    };
    f.feed.sortBy(owl::library::home::HomeFeed::ByName, true);
    QCOMPARE(f.feed.allMedia()->total(), 3);
    QCOMPARE(names(f.feed.allMedia()),
             QStringList({QStringLiteral("a.mp4"), QStringLiteral("b.mp4"),
                          QStringLiteral("c.mp4")}));
    QCOMPARE(f.feed.folderList()->total(), 2);
    f.feed.showFolder(f.url("v"));
    QCOMPARE(names(f.feed.folderFiles()),
             QStringList({QStringLiteral("a.mp4"), QStringLiteral("b.mp4")}));
    f.feed.searchFor(QStringLiteral("c"));
    QCOMPARE(names(f.feed.searchResults()),
             QStringList({QStringLiteral("c.mp4")}));
    // A new order reaches them all.
    f.feed.sortBy(owl::library::home::HomeFeed::ByName, false);
    QCOMPARE(names(f.feed.allMedia()).first(), QStringLiteral("c.mp4"));
    QCOMPARE(names(f.feed.folderFiles()).first(), QStringLiteral("b.mp4"));
    f.feed.showFolder(QUrl());
    f.feed.endSearch();
    QCOMPARE(f.feed.folderFiles()->total(), 0);
    QCOMPARE(f.feed.searchResults()->total(), 0);
  }

  // The view button: Masonry, Square, Double, List; kept.
  void viewCyclesAndIsKept() {
    owl::library::home::HomeFeed feed;
    QCOMPARE(feed.view(), owl::presentation::ui::TileLayout::Double);
    QSignalSpy changed(&feed, &owl::library::home::HomeFeed::viewChanged);
    feed.nextView();
    QCOMPARE(feed.view(), owl::presentation::ui::TileLayout::List);
    feed.nextView();
    QCOMPARE(feed.view(), owl::presentation::ui::TileLayout::Masonry);
    feed.nextView();  // Equal cropped squares (2026-12-15).
    QCOMPARE(feed.view(), owl::presentation::ui::TileLayout::Square);
    QCOMPARE(changed.count(), 3);
    QCOMPARE(owl::library::home::HomeFeed().view(),
             owl::presentation::ui::TileLayout::Square);
  }

  // One column (4) and Two columns (5) of before open as the masonry in one
  // or two columns, kept so: a column count chosen later stays.
  void oldViewsBecomeMasonryColumns() {
    using owl::presentation::ui::TileLayout;
    for (const auto& [saved, columns] : {std::pair{4, 1}, std::pair{5, 2}}) {
      QSettings().remove(QStringLiteral("home"));
      QSettings().setValue(QStringLiteral("home/view"), saved);
      owl::library::home::HomeFeed feed;
      QCOMPARE(feed.view(), TileLayout::Masonry);
      QCOMPARE(feed.columns(), columns);
      QCOMPARE(feed.masonryColumns(), columns);
      feed.setColumns(3);
      QCOMPARE(owl::library::home::HomeFeed().columns(), 3);
      QCOMPARE(owl::library::home::HomeFeed().view(), TileLayout::Masonry);
    }
    owl::library::home::HomeFeed feed;
    feed.setView(TileLayout::Square);
    feed.setView(TileLayout::Single);  // Asked as before: one column.
    QCOMPARE(feed.view(), TileLayout::Masonry);
    QCOMPARE(feed.columns(), 1);
  }

  // 2 to 4 columns only upright (the user's request, 2026-12-05): on its side
  // they show as Auto, kept for upright again; one column stays one.
  void columnsOnItsSide() {
    using owl::presentation::ui::TileLayout;
    owl::library::home::HomeFeed feed;
    feed.setView(TileLayout::Masonry);
    QCOMPARE(feed.columns(), 0);
    QSignalSpy shown(&feed,
                     &owl::library::home::HomeFeed::masonryColumnsChanged);
    feed.setColumns(3);
    QCOMPARE(feed.masonryColumns(), 3);
    feed.setUpright(false);
    QCOMPARE(feed.columns(), 3);
    QCOMPARE(feed.masonryColumns(), 0);
    feed.setUpright(true);
    QCOMPARE(feed.masonryColumns(), 3);
    QCOMPARE(shown.count(), 3);
    feed.setColumns(1);
    feed.setUpright(false);
    QCOMPARE(feed.masonryColumns(), 1);
    feed.setColumns(9);  // Not offered.
    QCOMPARE(feed.columns(), 1);
    feed.setView(TileLayout::Double);  // Columns only for the masonry.
    QVERIFY(!feed.masonry());
    QCOMPARE(feed.masonryColumns(), 0);
    QCOMPARE(owl::library::home::HomeFeed().columns(), 1);
  }

  // The eye (2026-12-15, the user: "um botão de olho que oculta os
  // controles e coisas na thumbs"): off at first, kept once on.
  void bareIsOffAndKept() {
    owl::library::home::HomeFeed feed;
    QVERIFY(!feed.bare());
    QSignalSpy changed(&feed, &owl::library::home::HomeFeed::bareChanged);
    feed.setBare(true);
    feed.setBare(true);
    QCOMPARE(changed.count(), 1);
    QVERIFY(owl::library::home::HomeFeed().bare());
    feed.setBare(false);
    QVERIFY(!owl::library::home::HomeFeed().bare());
  }

  // The masonry's titles (the "i"): off at first, kept once on.
  void namesAreOffAndKept() {
    owl::library::home::HomeFeed feed;
    QVERIFY(!feed.names());
    QSignalSpy changed(&feed, &owl::library::home::HomeFeed::namesChanged);
    feed.setNames(true);
    feed.setNames(true);  // Already on: no second signal.
    QCOMPARE(changed.count(), 1);
    QVERIFY(owl::library::home::HomeFeed().names());
    feed.setNames(false);
    QVERIFY(!owl::library::home::HomeFeed().names());
  }

  void emptyIndexGivesEmptyListsNotNulls() {
    QTemporaryDir dir;
    owl::library::database::MediaIndex index(
        {dir.filePath(QStringLiteral("missing"))});
    owl::library::home::PositionBook positions;
    owl::library::playlist::PlaylistLibrary library;
    owl::library::MediaLists lists;
    lists.classBegin();
    lists.setLibrary(&library);
    lists.componentComplete();
    owl::library::home::HomeFeed feed;
    feed.setIndex(&index);
    feed.setPositions(&positions);
    feed.setLists(&lists);
    QSignalSpy changed(&feed, &owl::library::home::HomeFeed::feedChanged);
    feed.refresh();
    QVERIFY(feed.scanning());
    QTRY_VERIFY(!feed.scanning());
    // Empty before and after: nothing to tell QML.
    QCOMPARE(changed.count(), 0);
    QVERIFY(feed.continueWatching().isEmpty());
    QVERIFY(feed.recentlyAdded().isEmpty());
    QVERIFY(feed.recommended().isEmpty());
    QVERIFY(feed.folders().isEmpty());
    // Through the meta-object too, as QML reads them: typed lists, not nulls.
    QCOMPARE(feed.property("folders").metaType(),
             QMetaType::fromType<QList<owl::library::home::HomeFolder>>());

    // Nothing set at all: still lists.
    owl::library::home::HomeFeed bare;
    bare.setIndex(nullptr);
    bare.refresh();
    QVERIFY(bare.recentlyAdded().isEmpty());
    QVERIFY(bare.search(QStringLiteral("a")).isEmpty());
  }

  // A length learnt for a tile changes that row in place: the other rows
  // are not made again. Each fact used to remake the whole of All media on
  // the GUI thread, which stalled the list on the phone while the
  // thumbnails came in (the user, 2026-12-14: "os engasgos que o app da").
  void factsChangeTheirRowsInPlace() {
    owl::media::thumbs::ThumbService thumbs;
    Fixture f;
    // More than the short lists hold (Recently added and Recommended,
    // made again each time: 28 tiles), so only All media made again
    // reaches it.
    constexpr int kFiles = 120;
    for (int i = 0; i < kFiles; ++i) {
      writeFile(f.path(QByteArray::number(i).append(".mp4").constData()),
                noon().addSecs(-i));
    }
    QVERIFY(f.walk());
    owl::library::home::HomeStream* all = f.feed.allMedia();
    QCOMPARE(all->total(), kFiles);
    const auto at = [all](int row) {
      return all
          ->data(all->index(row), owl::library::home::HomeStream::kItemRole)
          .value<owl::library::home::HomeItem>();
    };
    // The newest, on screen, and one past the first page, not shown yet.
    const QUrl shown = f.url("0.mp4");
    const QUrl later = f.url("30.mp4");
    owl::media::thumbs::ThumbService::Facts facts;
    facts.aspect = 1.5;
    facts.duration_ms = 65'000;
    facts.width = 1080;  // Upright: named by its shorter side.
    facts.height = 1920;
    owl::media::thumbs::thumbFacts().insert(shown.toString(), facts);
    owl::media::thumbs::thumbFacts().insert(later.toString(), facts);
    owl::media::thumbs::thumbFactsCalls() = 0;
    QSignalSpy reset(all, &QAbstractItemModel::modelReset);
    QSignalSpy changed(all, &QAbstractItemModel::dataChanged);
    emit thumbs.factsChanged({shown, later});
    QCOMPARE(at(0).source, shown);
    QCOMPARE(at(0).duration_ms, 65'000);
    QCOMPARE(at(0).aspect, 1.5);
    QCOMPARE(at(0).chip, QStringLiteral("01:05"));
    QCOMPARE(at(0).resolution, QStringLiteral("1080p"));
    QVERIFY(at(1).resolution.isEmpty());  // Not known yet.
    QCOMPARE(reset.count(), 0);
    QCOMPARE(changed.count(), 1);  // Row 30 is not shown: no word for it.
    QVERIFY2(owl::media::thumbs::thumbFactsCalls() < kFiles,
             qPrintable(QStringLiteral("%1 tiles made again")
                            .arg(owl::media::thumbs::thumbFactsCalls())));
    all->more();
    QCOMPARE(at(30).source, later);
    QCOMPARE(at(30).chip, QStringLiteral("01:05"));
  }

  // A fact for what only All media shows changes its row there; the short
  // lists, which don't show it, stay. The further the list was scrolled, the
  // more facts made them again (the phone, 2026-12-22: 92 times in 3 minutes,
  // 18 s of the GUI thread in the debug app).
  void factsOfAllMediaLeaveTheShortLists() {
    owl::media::thumbs::ThumbService thumbs;
    Fixture f;
    constexpr int kFiles = 120;
    for (int i = 0; i < kFiles; ++i) {
      writeFile(f.path(QByteArray::number(i).append(".mp4").constData()),
                noon().addSecs(-i));
    }
    QVERIFY(f.walk());
    owl::library::home::HomeStream* all = f.feed.allMedia();
    // Scrolled on, and the lists made again with that row shown.
    all->more();
    f.feed.setNowForTesting(noon().addSecs(30));
    QVERIFY(f.walk());
    const QUrl seen = f.url("30.mp4");
    QVERIFY(all->shownSources().contains(seen));
    owl::media::thumbs::ThumbService::Facts facts;
    facts.aspect = 1.5;
    facts.duration_ms = 65'000;
    owl::media::thumbs::thumbFacts().insert(seen.toString(), facts);
    owl::media::thumbs::thumbFactsCalls() = 0;
    QSignalSpy changed(all, &QAbstractItemModel::dataChanged);
    emit thumbs.factsChanged({seen});
    QCOMPARE(changed.count(), 1);
    // Its row alone, here and in the drawer's device list (MediaLists): the
    // short lists made again would ask for each of their 28 tiles.
    QVERIFY2(owl::media::thumbs::thumbFactsCalls() < 28,
             qPrintable(QStringLiteral("%1 tiles made again")
                            .arg(owl::media::thumbs::thumbFactsCalls())));
  }

  // Back at the Home, the lists are made again and the folders walked; a
  // walk that finds the same files leaves All media as it is (the lists
  // and the walk each remade it, twice a stall on every return).
  void aWalkThatFindsTheSameFilesKeepsAllMedia() {
    owl::media::thumbs::ThumbService thumbs;
    Fixture f;
    // More than the short lists hold (Recently added and Recommended,
    // made again each time: 28 tiles), so only All media made again
    // reaches it.
    constexpr int kFiles = 120;
    for (int i = 0; i < kFiles; ++i) {
      writeFile(f.path(QByteArray::number(i).append(".mp4").constData()),
                noon().addSecs(-i));
    }
    QVERIFY(f.walk());
    owl::media::thumbs::thumbFactsCalls() = 0;
    f.feed.setNowForTesting(noon().addSecs(30));
    QVERIFY(f.walk());
    QVERIFY2(owl::media::thumbs::thumbFactsCalls() < kFiles,
             qPrintable(QStringLiteral("%1 tiles made again")
                            .arg(owl::media::thumbs::thumbFactsCalls())));
    // A new file still reaches it.
    writeFile(f.path("new.mp4"), noon().addSecs(10));
    f.feed.setNowForTesting(noon().addSecs(60));
    QVERIFY(f.walk());
    QCOMPARE(f.feed.allMedia()->total(), kFiles + 1);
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
    QSignalSpy active(&f.feed, &owl::library::home::HomeFeed::activeChanged);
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

  // A file renamed or deleted from the home screen's item menu: walked again
  // at once, whatever the 30 s.
  void rescanWalksAtOnce() {
    Fixture f;
    writeFile(f.path("a.mp4"), noon());
    writeFile(f.path("b.mp4"), noon());
    QVERIFY(f.walk());
    QCOMPARE(f.feed.allMedia()->total(), 2);
    QVERIFY(QFile::remove(f.path("a.mp4")));
    f.feed.rescan();
    QVERIFY(f.feed.scanning());
    QTRY_VERIFY(!f.feed.scanning());
    QCOMPARE(f.feed.allMedia()->total(), 1);
  }
};

QTEST_MAIN(TestHomeFeed)
#include "tst_homefeed.moc"
