// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QLatin1String>
#include <QList>
#include <QPointF>
#include <QQuickItem>
#include <QRectF>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>
#include <algorithm>

#include "homefeed.h"
#include "homeitems.h"
#include "homestream.h"
#include "preferences.h"
#include "tilelayout.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The home screen's top line options (HomeTools) over a masonry tile: the
// tile names itself while the feed says so.
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Column {\n"
    "    id: column\n"
    "    required property HomeFeed feed\n"
    "    property bool inFolder: false\n"
    "    HomeTools {\n"
    "        objectName: \"homeTools\"\n"
    "        feed: column.feed\n"
    "        listTools: true\n"
    "        inFolder: column.inFolder\n"
    "    }\n"
    "    HomeMasonryTile {\n"
    "        width: 170\n"
    "        height: 240\n"
    "        showName: column.feed.names\n"
    "        bare: column.feed.bare\n"
    "        item: ({ name: \"clip.mp4\", chip: \"01:12\",\n"
    "                 source: \"file:///m/clip.mp4\" })\n"
    "    }\n"
    "}\n";

// The home screen's masonry in the view the feed says, in a phone's
// height: One column and Two columns lay out whole pictures, edge to edge.
const QByteArray kMasonryScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "HomeMasonry {\n"
    "    width: 360\n"
    "    height: 802\n"
    "    fixedColumns: feed.masonryColumns\n"
    "}\n";

// count media of the shape aspect, for a masonry.
QList<owl::library::home::HomeItem> media(int count, double aspect) {
  QList<owl::library::home::HomeItem> items;
  for (int n = 0; n < count; ++n) {
    owl::library::home::HomeItem item;
    item.source = QUrl::fromLocalFile(QStringLiteral("/m/%1.mp4").arg(n));
    item.name = QStringLiteral("%1.mp4").arg(n);
    item.aspect = aspect;
    items.append(item);
  }
  return items;
}

struct MasonryScene {
  owl::core::Preferences prefs{nullptr};
  owl::library::home::HomeFeed feed;
  owl::library::home::HomeStream stream;
  UiHarness ui;
  QQuickItem* root = nullptr;

  bool open() {
    root = ui.loadInline(
        kMasonryScene,
        {{QStringLiteral("feed"), QVariant::fromValue(&feed)},
         {QStringLiteral("stream"), QVariant::fromValue(&stream)}});
    return root != nullptr;
  }
  // The tiles on show, left to right then top to bottom.
  QList<QQuickItem*> tiles() const {
    QList<QQuickItem*> found;
    collect(root, found);
    std::ranges::sort(found, [](const QQuickItem* a, const QQuickItem* b) {
      return a->y() != b->y() ? a->y() < b->y() : a->x() < b->x();
    });
    return found;
  }
  // The visible masonry tiles under item, in the item tree.
  static void collect(QQuickItem* item, QList<QQuickItem*>& found) {
    const QList<QQuickItem*> children = item->childItems();
    for (QQuickItem* child : children) {
      if (child->objectName() == QLatin1String("masonryTile") &&
          child->isVisible()) {
        found.append(child);
      }
      collect(child, found);
    }
  }
};

struct Scene {
  owl::core::Preferences prefs{
      nullptr};  // The app's singleton (the tiles' hold time).
  owl::library::home::HomeFeed feed;
  UiHarness ui;  // After the feed: its items go first.
  QQuickItem* root = nullptr;

  bool open() {
    root = ui.loadInline(
        kScene, {{QStringLiteral("feed"), QVariant::fromValue(&feed)}});
    return root != nullptr;
  }
  QQuickItem* tools() const { return ui.find(QStringLiteral("homeTools")); }
  QQuickItem* button() const { return ui.find(QStringLiteral("namesButton")); }
  QQuickItem* name() const { return ui.find(QStringLiteral("tileName")); }
};

}  // namespace

// The masonry's titles under an "i" (the user's request, 2026-11-18: For
// you's Recommended showed only the picture and its length).
class TestUiHomeTitles : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // What a thumbnail is, a small drawing at its top left, and a video's
  // resolution at its bottom right (the user, 2026-12-24); bare, neither.
  void theTileSaysItsKindAndResolution_data() {
    QTest::addColumn<QByteArray>("type");
    QTest::newRow("masonry") << QByteArray("HomeMasonryTile");
    QTest::newRow("grid") << QByteArray("HomeTile");
  }

  void theTileSaysItsKindAndResolution() {
    QFETCH(const QByteArray, type);
    const owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* tile = ui.loadInline(
        "import QtQuick\nimport Ui\nimport io.qt.filenameprovider\n" + type +
            " {\n"
            "    width: 200\n"
            "    height: 200\n"
            "    item: ({ name: \"clip.mp4\", chip: \"01:12\", ext: \"mp4\",\n"
            "             kind: ItemKind.Video, resolution: \"1080p\",\n"
            "             source: \"file:///m/clip.mp4\" })\n"
            "}\n",
        {});
    QVERIFY(tile);
    QQuickItem* kind = ui.find(QStringLiteral("kindBadge"));
    QQuickItem* size = ui.find(QStringLiteral("resolutionBadge"));
    QQuickItem* length = ui.find(QStringLiteral("tileChip"));
    QQuickItem* pick = ui.find(QStringLiteral("pickBox"));
    QVERIFY(kind && size && length && pick);
    QCOMPARE(kind->property("shows").toString(), QStringLiteral("video"));
    QCOMPARE(size->property("text").toString(), QStringLiteral("1080p"));
    const auto place = [tile](QQuickItem* item) {
      return item->mapRectToItem(tile,
                                 QRectF(0, 0, item->width(), item->height()));
    };
    QVERIFY(place(kind).left() >= place(pick).right());
    QVERIFY(place(kind).right() < tile->width() / 2);
    QVERIFY(place(size).left() > tile->width() / 2);
    QVERIFY(place(size).right() <= place(length).left());
    // The square is its line alone: the picture shows through it.
    QCOMPARE(pick->property("color").value<QColor>().alpha(), 0);
    ui.shot(QStringLiteral("kind-") + QString::fromLatin1(type));
    tile->setProperty("bare", true);
    QTRY_VERIFY(!kind->isVisible());
    QVERIFY(!size->isVisible());
  }

  // Off at first; a tap on the "i" names the tile, another hides it again.
  void theButtonShowsAndHidesTheTitles() {
    Scene scene;
    scene.feed.setView(owl::presentation::ui::TileLayout::Masonry);
    QVERIFY(scene.open());
    QQuickItem* button = scene.button();
    QQuickItem* name = scene.name();
    QVERIFY(button);
    QVERIFY(name);
    QVERIFY(button->isVisible());
    QVERIFY(!name->isVisible());
    scene.ui.tap(button);
    QTRY_VERIFY(scene.feed.names());
    QTRY_VERIFY(name->isVisible());
    QCOMPARE(name->property("text").toString(), QStringLiteral("clip.mp4"));
    QVERIFY(button->property("active").toBool());
    scene.ui.shot(QStringLiteral("titles"));
    scene.ui.tap(button);
    QTRY_VERIFY(!scene.feed.names());
    QTRY_VERIFY(!name->isVisible());
  }

  // In One column too; Double row and List name their tiles anyway, so
  // there the "i" goes.
  void onlyWhereTheTilesHaveNoName() {
    Scene scene;
    scene.feed.setView(owl::presentation::ui::TileLayout::Single);
    QVERIFY(scene.open());
    QQuickItem* button = scene.button();
    QVERIFY(button);
    QVERIFY(button->isVisible());
    scene.feed.setView(owl::presentation::ui::TileLayout::Double);
    QTRY_VERIFY(!button->isVisible());
    scene.feed.setView(owl::presentation::ui::TileLayout::List);
    QTRY_VERIFY(!button->isVisible());
    scene.feed.setView(owl::presentation::ui::TileLayout::Square);
    QTRY_VERIFY(!button->isVisible());
  }

  // In the top line since design B (2026-11-19): a tap the next view, a
  // hold the four in a menu.
  void theViewButtonCyclesAndHoldPicks() {
    Scene scene;
    scene.feed.setView(owl::presentation::ui::TileLayout::Masonry);
    QVERIFY(scene.open());
    QQuickItem* view = scene.ui.find(QStringLiteral("viewButton"));
    QVERIFY(view);
    const owl::presentation::ui::TileLayout::ViewMode before =
        scene.feed.view();
    scene.ui.tap(view);
    QTRY_VERIFY(scene.feed.view() != before);
    QObject* menu = scene.root->findChild<QObject*>(QStringLiteral("viewMenu"));
    QVERIFY(menu);
    scene.ui.hold(view);
    QTRY_VERIFY(menu->property("opened").toBool());
    QVERIFY(scene.tools()->property("menuOpen").toBool());
  }

  // The view menu (ViewMenu, 2026-12-15): the four views, and with the
  // masonry its column count, Auto to 4; a tap on Square shows the squares
  // and takes the count away.
  void theMenuPicksViewsAndColumns() {
    Scene scene;
    scene.feed.setView(owl::presentation::ui::TileLayout::Masonry);
    QVERIFY(scene.open());
    QQuickItem* view = scene.ui.find(QStringLiteral("viewButton"));
    QVERIFY(view);
    QObject* menu = scene.root->findChild<QObject*>(QStringLiteral("viewMenu"));
    QVERIFY(menu);
    scene.ui.hold(view);
    QTRY_VERIFY(menu->property("opened").toBool());
    QQuickItem* combo = scene.ui.find(QStringLiteral("columnsCombo"));
    QVERIFY(combo);
    QTRY_VERIFY(combo->isVisible());
    QCOMPARE(combo->property("displayText").toString(), QStringLiteral("Auto"));
    scene.ui.tap(combo);
    QQuickItem* two = nullptr;
    QTRY_VERIFY((two = scene.ui.find(QStringLiteral("columns_2"))) != nullptr &&
                two->isVisible());
    scene.ui.shot(QStringLiteral("columns-combo"));
    scene.ui.tap(two);
    QTRY_COMPARE(scene.feed.columns(), 2);
    QTRY_COMPARE(combo->property("displayText").toString(),
                 QStringLiteral("2"));
    QQuickItem* square = scene.ui.find(QStringLiteral("view_6"));
    QVERIFY(square);
    scene.ui.tap(square);
    QTRY_COMPARE(scene.feed.view(), owl::presentation::ui::TileLayout::Square);
    QTRY_VERIFY(!menu->property("opened").toBool());
    QVERIFY(!combo->isVisible());
    QCOMPARE(scene.feed.columns(), 2);  // Kept for the masonry.
  }

  // One column: a tall video whole and the screen's whole width, upright
  // or on its side; Two columns: two across, from one edge to the other
  // (the user's requests, 2026-12-05: "uma coluna mostra uma e o duas
  // colunas mostra duas", "em todos os aparelhos"; 2026-12-16: "faz as
  // imagens irem de uma ponta a outra, tanto na vertical quanto na
  // horizontal, sem barra na lateral").
  void oneAndTwoColumnsShowWholePictures() {
    MasonryScene scene;
    scene.stream.setItems(media(4, 9.0 / 16.0));
    scene.feed.setView(owl::presentation::ui::TileLayout::Masonry);
    scene.feed.setColumns(1);
    QVERIFY(scene.open());
    // A tile's left and right edges on the masonry.
    const auto left = [&scene](QQuickItem* tile) {
      return tile->mapToItem(scene.root, QPointF(0, 0)).x();
    };
    const auto right = [&scene](QQuickItem* tile) {
      return tile->mapToItem(scene.root, QPointF(tile->width(), 0)).x();
    };
    for (const qreal width : {360.0, 540.0, 800.0}) {
      scene.root->setWidth(width);
      QTRY_VERIFY(!scene.tiles().isEmpty());
      QTRY_COMPARE(scene.tiles().constFirst()->width(), width);
      const QList<QQuickItem*> tiles = scene.tiles();
      QQuickItem* first = tiles.constFirst();
      QCOMPARE(first->height(), width * 16.0 / 9.0);
      QCOMPARE(left(first), 0.0);
      QCOMPARE(right(first), width);
      QVERIFY(tiles.size() < 2 || tiles.at(1)->y() > first->y());
    }
    scene.ui.shot(QStringLiteral("one-column"));
    scene.feed.setColumns(2);
    for (const qreal width : {360.0, 540.0, 800.0}) {
      scene.root->setWidth(width);
      QTRY_VERIFY(scene.tiles().size() >= 2);
      QTRY_COMPARE(right(scene.tiles().at(1)), width);
      const QList<QQuickItem*> tiles = scene.tiles();
      QCOMPARE(tiles.at(0)->y(), tiles.at(1)->y());  // Side by side.
      QCOMPARE(left(tiles.at(0)), 0.0);
      QVERIFY(tiles.at(1)->x() > tiles.at(0)->x() + tiles.at(0)->width());
      QVERIFY(tiles.size() < 3 || tiles.at(2)->y() > tiles.at(0)->y());
    }
    scene.ui.shot(QStringLiteral("two-columns"));
  }

  // The eye (2026-12-15): a tap bares the tiles (no ⋮, no length, no name
  // over the picture), another brings it all back.
  void theEyeBaresTheTiles() {
    Scene scene;
    scene.feed.setView(owl::presentation::ui::TileLayout::Masonry);
    scene.feed.setNames(true);
    QVERIFY(scene.open());
    QQuickItem* eye = scene.ui.find(QStringLiteral("bareButton"));
    QQuickItem* chip = scene.ui.find(QStringLiteral("tileChip"));
    QVERIFY(eye);
    QVERIFY(chip);
    QVERIFY(eye->isVisible());
    QTRY_VERIFY(chip->isVisible());
    QTRY_VERIFY(scene.name()->isVisible());
    scene.ui.tap(eye);
    QTRY_VERIFY(scene.feed.bare());
    QTRY_VERIFY(!chip->isVisible());
    QVERIFY(!scene.name()->isVisible());
    QVERIFY(eye->property("active").toBool());
    scene.ui.shot(QStringLiteral("bare"));
    scene.ui.tap(eye);
    QTRY_VERIFY(!scene.feed.bare());
    QTRY_VERIFY(chip->isVisible());
  }

  // "Add this folder" only in an open folder, where a tap asks for it.
  void addFolderOnlyInAFolder() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* add = scene.ui.find(QStringLiteral("addFolderButton"));
    QVERIFY(add);
    QVERIFY(!add->isVisible());
    scene.root->setProperty("inFolder", true);
    QTRY_VERIFY(add->isVisible());
    QSignalSpy asked(scene.tools(), SIGNAL(addFolder()));
    scene.ui.tap(add);
    QTRY_COMPARE(asked.count(), 1);
  }

  // The scroll bar (Settings → Appearance), off at first; dragged down, the
  // list goes far at once.
  void theScrollBarDragsTheList() {
    MasonryScene scene;
    scene.feed.setView(owl::presentation::ui::TileLayout::Masonry);
    scene.stream.setItems(media(60, 1.0));
    QVERIFY(scene.open());
    QTRY_VERIFY(!scene.tiles().isEmpty());
    const auto bar = [&scene] {
      return scene.ui.find(QStringLiteral("listScrollBar"));
    };
    QVERIFY(bar() == nullptr || !bar()->isVisible());
    scene.prefs.setScrollBar(true);
    QTRY_VERIFY(bar() != nullptr && bar()->isVisible());
    const double before = scene.root->property("contentY").toDouble();
    auto* handle = bar()->property("contentItem").value<QQuickItem*>();
    QVERIFY(handle);
    QTRY_VERIFY(handle->height() > 0);
    scene.ui.drag(handle, QPointF(0, 300));
    QTRY_VERIFY(scene.root->property("contentY").toDouble() > before + 600);
    scene.ui.shot(QStringLiteral("scrollbar"));
  }
};

QTEST_MAIN(TestUiHomeTitles)
#include "tst_ui_hometitles.moc"
