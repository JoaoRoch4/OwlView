// SPDX-License-Identifier: BSD-3-Clause

#include <QFile>
#include <QList>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <chrono>

#include "mediadb.h"
#include "posttags.h"
#include "searchquery.h"
#include "tagbrowser.h"
#include "tagcache.h"
#include "tagentry.h"

namespace {

namespace db = owl::library::database;
using owl::library::search::PickedTag;
using owl::library::search::SearchQuery;
using owl::library::search::TagBrowser;
using owl::library::search::TagSpace;
using owl::library::search::Term;

/** A library: general tags, two namespaces with "sonic", a colon's name. */
QList<db::TagEntry> library() {
  return {{QStringLiteral("blue_eyes"), {}, 5},
          {QStringLiteral("blonde_hair"), {}, 9},
          {QStringLiteral("short_hair"), {}, 2},
          {QStringLiteral("rouge_the_bat"), QStringLiteral("character"), 4},
          {QStringLiteral("sonic"), QStringLiteral("series"), 7},
          {QStringLiteral("sonic"), QStringLiteral("character"), 3},
          {QStringLiteral("fulano"), QStringLiteral("creator"), 1},
          {QStringLiteral("re:zero"), {}, 1}};
}

/** The rows, as `ns:name` (the name alone for a general tag). */
QStringList rows(const TagBrowser& browser) {
  QStringList found;
  for (int row = 0; row < browser.rowCount(); ++row) {
    const QModelIndex at = browser.index(row);
    const QString ns = at.data(TagBrowser::NsRole).toString();
    const QString name = at.data(TagBrowser::NameRole).toString();
    found.append(ns.isEmpty() ? name : ns + QLatin1Char(':') + name);
  }
  return found;
}

/** The row of `ns:name` (or name), -1 when not shown. */
int rowOf(const TagBrowser& browser, const QString& tag) {
  return static_cast<int>(rows(browser).indexOf(tag));
}

/** The chip of id. */
TagSpace chip(const TagBrowser& browser, const QString& id) {
  for (const TagSpace& space : browser.spaces()) {
    if (space.id == id) return space;
  }
  return {};
}

}  // namespace

// The tags window's list (TagBrowser): filter, chips, order, marks, and the
// query it hands the search.
class TestTagBrowser : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Each test starts from the default order and chip.
  void init() {
    QFile::remove(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
        QStringLiteral("/tagwindow.bin"));
  }

  // "blue eyes" finds blue_eyes: spaces as `_`, a part of the name.
  void theFilterFindsWithSpaces() {
    TagBrowser browser;
    browser.setTags(library());
    browser.setFilter(QStringLiteral("Blue Eyes"));
    QCOMPARE(rows(browser), QStringList{QStringLiteral("blue_eyes")});
    browser.setFilter(QStringLiteral("hair"));
    QCOMPARE(browser.shown(), 2);
    browser.setFilter(QStringLiteral("nothing"));
    QCOMPARE(browser.shown(), 0);
    QCOMPARE(browser.total(), 8);
  }

  // The chips count the library whatever the filter; one on keeps its tags.
  void theChipsCountAndFilter() {
    TagBrowser browser;
    browser.setTags(library());
    browser.setFilter(QStringLiteral("sonic"));
    QCOMPARE(chip(browser, QStringLiteral("all")).count, 8);
    QCOMPARE(chip(browser, QStringLiteral("general")).count, 4);
    QCOMPARE(chip(browser, QStringLiteral("character")).count, 2);
    QCOMPARE(chip(browser, QStringLiteral("series")).count, 1);
    QCOMPARE(chip(browser, QStringLiteral("meta")).count, 0);
    QVERIFY(chip(browser, QStringLiteral("all")).on);
    browser.setSpace(QStringLiteral("series"));
    QVERIFY(chip(browser, QStringLiteral("series")).on);
    QCOMPARE(rows(browser), QStringList{QStringLiteral("series:sonic")});
    browser.setFilter({});
    browser.setSpace(QStringLiteral("general"));
    QCOMPARE(browser.shown(), 4);
  }

  // The most used first (then the name), or A–Z.
  void theTwoOrders() {
    TagBrowser browser;
    browser.setTags(library());
    QCOMPARE(rows(browser).mid(0, 3),
             (QStringList{QStringLiteral("blonde_hair"),
                          QStringLiteral("series:sonic"),
                          QStringLiteral("blue_eyes")}));
    browser.setByName(true);
    QCOMPARE(
        rows(browser),
        (QStringList{
            QStringLiteral("blonde_hair"), QStringLiteral("blue_eyes"),
            QStringLiteral("creator:fulano"), QStringLiteral("re:zero"),
            QStringLiteral("character:rouge_the_bat"),
            QStringLiteral("short_hair"), QStringLiteral("character:sonic"),
            QStringLiteral("series:sonic")}));
  }

  // A tap: included, again excluded, again loose; picked follows.
  void aTapCyclesTheMark() {
    TagBrowser browser;
    browser.setTags(library());
    const int row = rowOf(browser, QStringLiteral("short_hair"));
    const QModelIndex at = browser.index(row);
    browser.cycle(row);
    QCOMPARE(at.data(TagBrowser::MarkRole).toInt(), 1);
    QCOMPARE(browser.picked().size(), 1);
    QVERIFY(!browser.picked().front().excluded);
    browser.cycle(row);
    QCOMPARE(at.data(TagBrowser::MarkRole).toInt(), 2);
    QVERIFY(browser.picked().front().excluded);
    QCOMPARE(browser.searchText(), QStringLiteral("-short_hair"));
    browser.cycle(row);
    QCOMPARE(at.data(TagBrowser::MarkRole).toInt(), 0);
    QVERIFY(browser.picked().isEmpty());
  }

  // The bar's tags marked; its other words kept, first, as they were.
  void beginMarksTheBarsTags() {
    TagBrowser browser;
    browser.setTags(library());
    browser.begin(QStringLiteral(
        "blonde_hair -short_hair creator:fulano title_word ~a ~b sonic* "
        "sonic"));
    const QList<PickedTag> picked = browser.picked();
    QCOMPARE(picked.size(), 5);
    QVERIFY(picked[0] == (PickedTag{QStringLiteral("blonde_hair"), {}, false}));
    QVERIFY(picked[1] == (PickedTag{QStringLiteral("short_hair"), {}, true}));
    QVERIFY(picked[2] == (PickedTag{QStringLiteral("fulano"),
                                    QStringLiteral("creator"), false}));
    // A name without a namespace: every namespace that has it.
    QCOMPARE(picked[3].name, QStringLiteral("sonic"));
    QCOMPARE(picked[4].name, QStringLiteral("sonic"));
    QCOMPARE(browser.searchText(),
             QStringLiteral("title_word ~a ~b sonic* blonde_hair "
                            "creator:fulano sonic -short_hair"));
  }

  // begin() before the list came: applied when it comes.
  void beginWaitsForTheList() {
    TagBrowser browser;
    browser.begin(QStringLiteral("blonde_hair"));
    QVERIFY(browser.picked().isEmpty());
    browser.setTags(library());
    QCOMPARE(browser.picked().size(), 1);
    QCOMPARE(browser.index(rowOf(browser, QStringLiteral("blonde_hair")))
                 .data(TagBrowser::MarkRole)
                 .toInt(),
             1);
  }

  // What the window hands over is what the search reads back: the bar
  // finds what the window showed (a namespace's tag, a colon's name).
  void theSearchReadsBackThePicks() {
    TagBrowser browser;
    browser.setTags(library());
    browser.cycle(rowOf(browser, QStringLiteral("character:rouge_the_bat")));
    browser.cycle(rowOf(browser, QStringLiteral("series:sonic")));
    const int colon = rowOf(browser, QStringLiteral("re:zero"));
    browser.cycle(colon);
    browser.cycle(colon);
    const SearchQuery query = SearchQuery::parse(browser.searchText());
    QVERIFY(query.plain ==
            (QList<Term>{
                {QStringLiteral("character"), QStringLiteral("rouge_the_bat"),
                 false},
                {QStringLiteral("series"), QStringLiteral("sonic"), false}}));
    QVERIFY(query.excluded ==
            (QList<Term>{{QString(), QStringLiteral("re:zero"), false}}));
    QVERIFY(query.anyOf.isEmpty());
  }

  // A new list (the database after the cache) keeps the filter, the chip
  // and the marks.
  void aNewListKeepsTheWindow() {
    TagBrowser browser;
    browser.setTags(library());
    browser.setFilter(QStringLiteral("son"));
    browser.setSpace(QStringLiteral("series"));
    browser.cycle(rowOf(browser, QStringLiteral("series:sonic")));
    QList<db::TagEntry> more = library();
    more.append({QStringLiteral("sonic_boom"), {}, 1});
    browser.setTags(more);
    QCOMPARE(browser.filter(), QStringLiteral("son"));
    QCOMPARE(browser.space(), QStringLiteral("series"));
    QCOMPARE(browser.picked().size(), 1);
    QCOMPARE(browser.index(0).data(TagBrowser::MarkRole).toInt(), 1);
    QCOMPARE(browser.total(), 9);
  }

  // load(): on the window's thread, from the database; the cache made then,
  // and read by the next opening.
  void loadReadsTheDatabaseThenTheCache() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    db::MediaDb media(dir.filePath(QStringLiteral("media.db")));
    QVERIFY(media.isOpen());
    const QString file = dir.filePath(QStringLiteral("a.jpg"));
    QFile(file).open(QIODevice::WriteOnly);
    QVERIFY(media.putFileTags(
        file, 1,
        {owl::library::post::PostTag{{}, QStringLiteral("solo")},
         owl::library::post::PostTag{QStringLiteral("character"),
                                     QStringLiteral("rouge_the_bat")}}));
    const QString cache_path = dir.filePath(QStringLiteral("tags.bin"));
    db::TagCache cache(&media, cache_path);
    cache.setDelay(std::chrono::milliseconds{0});
    {
      TagBrowser browser;
      browser.load();
      QVERIFY(browser.loading());
      QTRY_VERIFY(!browser.loading());
      QCOMPARE(browser.total(), 2);
    }
    cache.wait();
    const auto kept = db::TagCache::read(cache_path);
    QVERIFY(kept.has_value());
    QCOMPARE(kept->stamp, media.tagStamp());
    TagBrowser again;
    again.load();
    QTRY_VERIFY(!again.loading());
    QCOMPARE(again.total(), 2);
  }
};

QTEST_MAIN(TestTagBrowser)
#include "tst_tagbrowser.moc"
