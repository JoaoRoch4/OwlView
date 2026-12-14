// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLatin1String>
#include <QList>
#include <QQuickItem>
#include <QRectF>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QTime>
#include <QVariant>

#include "fileactions_stub.h"
#include "homefeed.h"
#include "homeitems.h"
#include "homestream.h"
#include "mediadb.h"
#include "mediaindex.h"
#include "medialists.h"
#include "playlistlibrary.h"
#include "positionbook.h"
#include "posttags.h"
#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The home screen whole, as UiMain holds it.
const QByteArray kScene =
    "import QtQuick\n"
    "import MediaPlayer\n"
    "import io.qt.filenameprovider\n"
    "HomeScreen {\n"
    "    width: 360\n"
    "    height: 802\n"
    "}\n";

QDateTime noon() { return {QDate(2026, 10, 23), QTime(12, 0)}; }

// The home screen over a folder of media and a database of their tags, as
// main() makes it: the database first (MediaDb::instance()), then the feed
// walked once.
struct Scene {
  owl::core::Preferences prefs{nullptr};  // The app's singleton.
  QTemporaryDir data;
  owl::library::database::MediaDb db{data.path() + QStringLiteral("/media.db")};
  QTemporaryDir dir;
  owl::library::database::MediaIndex index{{dir.path()}};
  owl::library::home::PositionBook positions;
  owl::library::playlist::PlaylistLibrary library;
  owl::library::MediaLists lists;
  owl::library::home::HomeFeed feed;
  owl::storage::FileActions actions;
  UiHarness ui;  // After the C++ objects: its items go first.
  QQuickItem* home = nullptr;

  QString path(const char* name) const {
    return QFileInfo(dir.path()).absoluteFilePath() + QLatin1Char('/') +
           QLatin1String(name);
  }

  // name in the folder, tagged with each of tags (general ones).
  bool add(const char* name, const QStringList& tags) {
    QFile file(path(name));
    if (!file.open(QIODevice::WriteOnly) || file.write("x") != 1) return false;
    file.close();
    if (tags.isEmpty()) return true;
    QList<owl::library::post::PostTag> posts;
    for (const QString& tag : tags) posts.append({QString(), tag});
    return db.putFileTags(path(name), 1, posts);
  }

  // The feed walked, the home screen shown, its search open.
  bool open() {
    lists.classBegin();
    lists.setLibrary(&library);
    lists.componentComplete();
    feed.setNowForTesting(noon());
    feed.setIndex(&index);
    feed.setPositions(&positions);
    feed.setLists(&lists);
    feed.refresh();
    if (!feed.scanning() ||
        !QTest::qWaitFor([this] { return !feed.scanning(); }, 10000)) {
      return false;
    }
    home = ui.loadInline(
        kScene,
        {{QStringLiteral("feed"), QVariant::fromValue(&feed)},
         {QStringLiteral("library"), QVariant::fromValue(&library)},
         {QStringLiteral("fileActions"), QVariant::fromValue(&actions)}});
    if (!home) return false;
    ui.tap(ui.find(QStringLiteral("homeSearchButton")));
    return QTest::qWaitFor([this] {
      QQuickItem* bar = field();
      return bar && bar->isVisible() && bar->hasActiveFocus();
    });
  }

  QQuickItem* field() const {
    return ui.find(QStringLiteral("homeSearchField"));
  }
  QString text() const { return field()->property("text").toString(); }

  // An item by objectName, while it shows.
  QQuickItem* shownItem(const QString& name) const {
    QQuickItem* item = ui.find(name);
    return item && item->isVisible() ? item : nullptr;
  }
  QQuickItem* star() const { return ui.find(QStringLiteral("searchFavorite")); }
  bool starLit() const { return star()->property("active").toBool(); }
  // The saved search at index in ⌄'s menu, while it shows.
  QQuickItem* savedRow(int index) const {
    return shownItem(QStringLiteral("savedSearch-%1").arg(index));
  }

  // The suggestion row at index, while it shows.
  QQuickItem* hint(int index) const {
    QQuickItem* row = ui.find(QStringLiteral("tagHint-%1").arg(index));
    return row && row->isVisible() ? row : nullptr;
  }
  QString hintName(int index) const {
    QQuickItem* row = hint(index);
    return row ? UiHarness::inside(row, QStringLiteral("tagHintName"))
                     ->property("text")
                     .toString()
               : QString();
  }

  // The names the search shows, in order.
  QStringList shown() const {
    const owl::library::home::HomeStream* stream = feed.searchResults();
    QStringList names;
    for (int row = 0; row < stream->rowCount({}); ++row) {
      names.append(stream
                       ->data(stream->index(row),
                              owl::library::home::HomeStream::kItemRole)
                       .value<owl::library::home::HomeItem>()
                       .name);
    }
    return names;
  }
};

}  // namespace

// The Home's search by tags through the screen (the spec's "A tela"): the
// suggestions under the bar, a tap that puts a tag in it, the filters, the
// title's group before the tags'.
class TestUiHomeSearch : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
    // No searches kept from the test before (searches.json).
    const QString state =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir(state).removeRecursively();
    QDir().mkpath(state);
  }

  // The field has a row of its own, under the buttons, nearly the screen's
  // width, and the filters under it (the user's print of 2026-12-14: beside
  // the buttons it was a sliver, "extremamente estreito").
  void theFieldHasItsOwnRow() {
    Scene scene;
    QVERIFY(scene.add("a.png", {QStringLiteral("blonde")}));
    QVERIFY(scene.open());
    const auto rect = [](QQuickItem* item) {
      return item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
    };
    QQuickItem* kind = scene.shownItem(QStringLiteral("searchKind"));
    QVERIFY(kind);
    // Waited for: the row lays its buttons out on the next frame.
    QTRY_VERIFY2(rect(scene.field()).top() >= rect(scene.star()).bottom(),
                 "the field beside the buttons");
    QVERIFY2(scene.field()->width() >= scene.home->width() * 0.7,
             "the field narrow");
    QVERIFY2(rect(kind).top() >= rect(scene.field()).bottom(),
             "the filters over the field");
    scene.ui.shot(QStringLiteral("searchbar"));
    // Typing still goes to it.
    scene.ui.type(QStringLiteral("blo"));
    QTRY_COMPARE(scene.hintName(0), QStringLiteral("blonde"));
  }

  // "blu" typed: "blue eyes" is offered (the `_` as a space); a tap makes
  // the bar "blue_eyes " and its media show.
  void aHintTappedSearchesTheTag() {
    Scene scene;
    QVERIFY(scene.add("a.png",
                      {QStringLiteral("blue_eyes"), QStringLiteral("blonde")}));
    QVERIFY(scene.add("b.png", {QStringLiteral("blue_eyes")}));
    QVERIFY(scene.add("cat.png", {}));
    QVERIFY(scene.open());
    scene.ui.type(QStringLiteral("blu"));
    QTRY_COMPARE(scene.hintName(0), QStringLiteral("blue eyes"));
    QCOMPARE(UiHarness::inside(scene.hint(0), QStringLiteral("tagHintUses"))
                 ->property("text")
                 .toString(),
             QStringLiteral("2"));
    scene.ui.tap(scene.hint(0));
    QCOMPARE(scene.text(), QStringLiteral("blue_eyes "));
    // The bar keeps the focus; the last word is empty, so the list goes.
    QVERIFY(scene.field()->hasActiveFocus());
    QTRY_VERIFY(!scene.hint(0));
    QTRY_COMPARE(scene.shown().size(), 2);
    QStringList names = scene.shown();
    names.sort();
    QCOMPARE(names,
             QStringList({QStringLiteral("a.png"), QStringLiteral("b.png")}));
  }

  // #: the tags window opens with the bar's tags marked (blonde_hair
  // included, short_hair excluded); a tap includes blue_eyes; Search puts
  // the query in the bar, which finds its media, and the window closes.
  void theTagWindowFromTheBar() {
    Scene scene;
    QVERIFY(scene.add("a.png", {QStringLiteral("blonde_hair"),
                                QStringLiteral("short_hair")}));
    QVERIFY(scene.add(
        "b.png", {QStringLiteral("blonde_hair"), QStringLiteral("blue_eyes")}));
    QVERIFY(scene.open());
    scene.field()->setProperty("text",
                               QStringLiteral("blonde_hair -short_hair"));
    scene.ui.tap(scene.ui.find(QStringLiteral("searchTags")));
    QTRY_VERIFY(scene.shownItem(QStringLiteral("tagRow-blue_eyes")));
    QCOMPARE(scene.ui.find(QStringLiteral("tagRow-blonde_hair"))
                 ->property("mark")
                 .toInt(),
             1);
    QCOMPARE(scene.ui.find(QStringLiteral("tagRow-short_hair"))
                 ->property("mark")
                 .toInt(),
             2);
    scene.ui.shot(QStringLiteral("tagwindow"));
    scene.ui.tap(scene.ui.find(QStringLiteral("tagRow-blue_eyes")));
    QTRY_COMPARE(scene.ui.find(QStringLiteral("tagRow-blue_eyes"))
                     ->property("mark")
                     .toInt(),
                 1);
    scene.ui.tap(scene.ui.find(QStringLiteral("tagSearch")));
    QTRY_COMPARE(scene.text(),
                 QStringLiteral("blonde_hair blue_eyes -short_hair"));
    QTRY_VERIFY(!scene.shownItem(QStringLiteral("tagList")));
    QTRY_COMPARE(scene.shown(), QStringList{QStringLiteral("b.png")});
  }

  // The rail's Tags: the window empty, the filter narrowing the list; ✕
  // closes it.
  void theTagWindowFromTheRail() {
    Scene scene;
    QVERIFY(scene.add(
        "a.png", {QStringLiteral("blonde_hair"), QStringLiteral("blue_eyes")}));
    QVERIFY(scene.open());
    scene.ui.tap(scene.ui.find(QStringLiteral("rail_tags")));
    QTRY_VERIFY(scene.shownItem(QStringLiteral("tagRow-blue_eyes")));
    QVERIFY(scene.shownItem(QStringLiteral("tagPickHint")));
    QQuickItem* filter = scene.ui.find(QStringLiteral("tagFilter"));
    filter->forceActiveFocus();
    scene.ui.type(QStringLiteral("blue"));
    QTRY_VERIFY(!scene.shownItem(QStringLiteral("tagRow-blonde_hair")));
    QVERIFY(scene.shownItem(QStringLiteral("tagRow-blue_eyes")));
    scene.ui.tap(scene.ui.find(QStringLiteral("tagWindowClose")));
    QTRY_VERIFY(!scene.shownItem(QStringLiteral("tagList")));
  }

  // Esc closes the suggestions, and the next letter brings them back.
  void escapeClosesTheHints() {
    Scene scene;
    QVERIFY(scene.add("a.png", {QStringLiteral("blonde")}));
    QVERIFY(scene.open());
    scene.ui.type(QStringLiteral("bl"));
    QTRY_VERIFY(scene.hint(0));
    QTest::keyClick(&scene.ui.view(), Qt::Key_Escape);
    QTRY_VERIFY(!scene.hint(0));
    QVERIFY(scene.home->property("searching").toBool());
    scene.ui.type(QStringLiteral("o"));
    QTRY_VERIFY(scene.hint(0));
  }

  // A `-` tag takes its media out.
  void aMinusTagTakesOut() {
    Scene scene;
    QVERIFY(scene.add("a.png",
                      {QStringLiteral("blue_eyes"), QStringLiteral("blonde")}));
    QVERIFY(scene.add("b.png", {QStringLiteral("blue_eyes")}));
    QVERIFY(scene.open());
    scene.field()->setProperty("text", QStringLiteral("blue_eyes -blonde"));
    QTRY_COMPARE(scene.shown(), QStringList({QStringLiteral("b.png")}));
  }

  // The title's group comes first, and the grid's title counts both.
  void theTitlesGroupFirst() {
    Scene scene;
    QVERIFY(scene.add("blonde_girl.png", {}));
    QVERIFY(scene.add("x.png", {QStringLiteral("blonde")}));
    QVERIFY(scene.open());
    scene.ui.type(QStringLiteral("blonde"));
    QTRY_COMPARE(scene.shown(), QStringList({QStringLiteral("blonde_girl.png"),
                                             QStringLiteral("x.png")}));
    QQuickItem* grid = scene.ui.find(QStringLiteral("searchGrid"));
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("title").toString(),
                 QStringLiteral("1 by title · 1 by tags"));
  }

  // The filter row: the kind's menu keeps the videos alone, the least
  // terms' the media meeting two.
  void theFiltersNarrowTheSearch() {
    Scene scene;
    QVERIFY(scene.add("a.png",
                      {QStringLiteral("blue_eyes"), QStringLiteral("blonde")}));
    QVERIFY(scene.add("clip.mp4", {QStringLiteral("blue_eyes")}));
    QVERIFY(scene.open());
    scene.field()->setProperty("text", QStringLiteral("blue_eyes blonde"));
    QTRY_COMPARE(scene.shown(), QStringList({QStringLiteral("a.png"),
                                             QStringLiteral("clip.mp4")}));

    QQuickItem* kind = scene.ui.find(QStringLiteral("searchKind"));
    QVERIFY(kind && kind->isVisible());
    scene.ui.tap(kind);
    QTRY_VERIFY(scene.ui.find(QStringLiteral("searchKind-video")) &&
                scene.ui.find(QStringLiteral("searchKind-video"))->isVisible());
    scene.ui.tap(scene.ui.find(QStringLiteral("searchKind-video")));
    QTRY_COMPARE(scene.feed.searchKind(), QStringLiteral("video"));
    QTRY_COMPARE(scene.shown(), QStringList({QStringLiteral("clip.mp4")}));
    QCOMPARE(kind->property("text").toString(), QStringLiteral("Videos"));

    scene.ui.tap(kind);
    QTRY_VERIFY(scene.ui.find(QStringLiteral("searchKind-all")) &&
                scene.ui.find(QStringLiteral("searchKind-all"))->isVisible());
    scene.ui.tap(scene.ui.find(QStringLiteral("searchKind-all")));
    QTRY_COMPARE(scene.feed.searchKind(), QString());

    QQuickItem* terms = scene.ui.find(QStringLiteral("searchMinTerms"));
    QVERIFY(terms && terms->isVisible());
    scene.ui.tap(terms);
    QTRY_VERIFY(scene.ui.find(QStringLiteral("searchMinTerms-2")) &&
                scene.ui.find(QStringLiteral("searchMinTerms-2"))->isVisible());
    scene.ui.tap(scene.ui.find(QStringLiteral("searchMinTerms-2")));
    QTRY_COMPARE(scene.feed.minTerms(), 2);
    QTRY_COMPARE(scene.shown(), QStringList({QStringLiteral("a.png")}));
  }

  // ☆ keeps the bar's search; another search, then ⌄ and a tap on it, and
  // the bar and the grid are back on it, ☆ lit.
  void aStarredSearchComesBack() {
    Scene scene;
    QVERIFY(scene.add("a.png", {QStringLiteral("blue_eyes")}));
    QVERIFY(scene.add("b.png", {QStringLiteral("blonde")}));
    QVERIFY(scene.open());
    QVERIFY(scene.star() && scene.star()->isVisible());
    // An empty bar looks for nothing: ☆ can't keep it, and ⌄ has nothing.
    QVERIFY(!scene.star()->isEnabled());
    QVERIFY(!scene.shownItem(QStringLiteral("savedSearches")));

    scene.field()->setProperty("text", QStringLiteral("blue_eyes"));
    QTRY_VERIFY(scene.star()->isEnabled());
    QVERIFY(!scene.starLit());
    scene.ui.tap(scene.star());
    QTRY_VERIFY(scene.starLit());
    QTRY_VERIFY(scene.shownItem(QStringLiteral("savedSearches")));

    scene.field()->setProperty("text", QStringLiteral("blonde"));
    QTRY_COMPARE(scene.shown(), QStringList({QStringLiteral("b.png")}));
    QTRY_VERIFY(!scene.starLit());

    scene.ui.tap(scene.shownItem(QStringLiteral("savedSearches")));
    QTRY_VERIFY(scene.savedRow(0));
    QCOMPARE(scene.savedRow(0)->property("text").toString(),
             QStringLiteral("blue_eyes"));
    scene.ui.tap(scene.savedRow(0));
    QTRY_COMPARE(scene.text(), QStringLiteral("blue_eyes"));
    QTRY_COMPARE(scene.shown(), QStringList({QStringLiteral("a.png")}));
    QTRY_VERIFY(scene.starLit());
  }

  // Enter keeps the search, with its filters, among the recent ones; a tap
  // on it puts the filters back too, and ☆ again takes the favourite out.
  void enterKeepsItWithItsFilters() {
    Scene scene;
    QVERIFY(scene.add("a.png", {QStringLiteral("blonde")}));
    QVERIFY(scene.add("clip.mp4", {QStringLiteral("blonde")}));
    QVERIFY(scene.open());
    scene.feed.setSearchKind(QStringLiteral("video"));
    scene.ui.type(QStringLiteral("blonde"));
    QTest::keyClick(&scene.ui.view(), Qt::Key_Return);
    QTRY_VERIFY(scene.shownItem(QStringLiteral("savedSearches")));

    // Another search, every kind.
    scene.feed.setSearchKind(QString());
    scene.field()->setProperty("text", QString());
    QTRY_COMPARE(scene.feed.searchKind(), QString());

    scene.ui.tap(scene.shownItem(QStringLiteral("savedSearches")));
    QTRY_VERIFY(scene.savedRow(0));
    QCOMPARE(scene.savedRow(0)->property("text").toString(),
             QStringLiteral("blonde · Videos"));
    scene.ui.tap(scene.savedRow(0));
    QTRY_COMPARE(scene.text(), QStringLiteral("blonde"));
    QTRY_COMPARE(scene.feed.searchKind(), QStringLiteral("video"));
    QTRY_COMPARE(scene.shown(), QStringList({QStringLiteral("clip.mp4")}));

    scene.ui.tap(scene.star());
    QTRY_VERIFY(scene.starLit());
    scene.ui.tap(scene.star());
    QTRY_VERIFY(!scene.starLit());
  }
};

QTEST_MAIN(TestUiHomeSearch)
#include "tst_ui_homesearch.moc"
