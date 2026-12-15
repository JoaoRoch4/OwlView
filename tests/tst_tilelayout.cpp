// SPDX-License-Identifier: BSD-3-Clause

#include <QSettings>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTest>
#include <initializer_list>

#include "tilelayout.h"

namespace {

constexpr int kAspectRole = Qt::UserRole + 1;

// A drawer's source model: only the items' shapes (width / height).
QStandardItemModel* itemsOf(QObject* parent,
                            std::initializer_list<double> aspects) {
  auto* model = new QStandardItemModel(parent);
  model->setItemRoleNames({{kAspectRole, "aspect"}});
  for (const double aspect : aspects) {
    auto* item = new QStandardItem;
    item->setData(aspect, kAspectRole);
    model->appendRow(item);
  }
  return model;
}

constexpr int kFolderRole = Qt::UserRole + 2;
constexpr int kDepthRole = Qt::UserRole + 3;

// The file browser's source: a folder open at the top (depth 0), two videos
// in it (depth 1) and a folder in it (depth 1).
QStandardItemModel* treeOf(QObject* parent) {
  auto* model = new QStandardItemModel(parent);
  model->setItemRoleNames({{kAspectRole, "aspect"},
                           {kFolderRole, "isFolder"},
                           {kDepthRole, "depth"}});
  const auto add = [model](bool folder, int depth) {
    auto* item = new QStandardItem;
    item->setData(1.78, kAspectRole);
    item->setData(folder, kFolderRole);
    item->setData(depth, kDepthRole);
    model->appendRow(item);
  };
  add(true, 0);
  add(false, 1);
  add(false, 1);
  add(true, 1);
  return model;
}

// The width of the first frame of the layout's row.
int firstTileWidth(const owl::presentation::ui::TileLayout& layout, int row) {
  const auto* tiles = qobject_cast<const QAbstractItemModel*>(
      layout
          .data(layout.index(row),
                owl::presentation::ui::TileLayout::kTilesRole)
          .value<QObject*>());
  return tiles ? tiles
                     ->data(tiles->index(0, 0),
                            owl::presentation::ui::TileRow::kTileWidthRole)
                     .toInt()
               : -1;
}

int itemsInRow(const owl::presentation::ui::TileLayout& layout, int row) {
  const auto* tiles = qobject_cast<const QAbstractItemModel*>(
      layout
          .data(layout.index(row),
                owl::presentation::ui::TileLayout::kTilesRole)
          .value<QObject*>());
  return tiles ? tiles->rowCount(QModelIndex()) : -1;
}

// A phone in portrait: the drawer's width less its padding.
void portrait(owl::presentation::ui::TileLayout& layout) {
  layout.setWidth(340);
  layout.setGap(6);
  layout.setRowHeight(200);
}

}  // namespace

class TestTileLayout : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() { QSettings().clear(); }

  void doubleRowHoldsTwoPerRow() {
    owl::presentation::ui::TileLayout layout;
    layout.setMode(owl::presentation::ui::TileLayout::Double);
    // Tall pictures would fit five to a row at the old Small height.
    layout.setModel(
        itemsOf(&layout, {0.56, 0.56, 0.56, 0.56, 0.56, 1.78, 1.78}));
    portrait(layout);
    QTRY_COMPARE(layout.rowCount(QModelIndex()), 4);
    for (int row = 0; row < 3; ++row) QCOMPARE(itemsInRow(layout, row), 2);
    QCOMPARE(itemsInRow(layout, 3), 1);
  }

  void masonryRowsHoldAtMostTwo() {
    owl::presentation::ui::TileLayout
        layout;  // Masonry, as in landscape: rows, not the feed.
    layout.setModel(itemsOf(&layout, {0.56, 0.56, 0.56, 0.56, 0.56, 0.56}));
    layout.setWidth(760);
    layout.setGap(6);
    layout.setRowHeight(146);
    QTRY_VERIFY(layout.rowCount(QModelIndex()) > 0);
    int items = 0;
    for (int row = 0; row < layout.rowCount(QModelIndex()); ++row) {
      QVERIFY(itemsInRow(layout, row) <= 2);
      items += itemsInRow(layout, row);
    }
    QCOMPARE(items, 6);
  }

  void masonryFeedIsOneAcross() {
    owl::presentation::ui::TileLayout layout;
    layout.setFeed(true);
    layout.setModel(itemsOf(&layout, {1.78, 0.56, 1.0}));
    portrait(layout);
    QTRY_COMPARE(layout.rowCount(QModelIndex()), 3);
    for (int row = 0; row < 3; ++row) QCOMPARE(itemsInRow(layout, row), 1);
  }

  // The user's request of 2026-11-16: the frames take the whole width inside
  // an open folder too; the folders' headers (and List's lines) keep the
  // indent that shows the tree.
  void framesInAFolderTakeTheWholeWidth() {
    owl::presentation::ui::TileLayout layout;
    layout.setFeed(true);
    layout.setModel(treeOf(&layout));
    portrait(layout);
    // The header, the two videos (one row each, feed), the inner header.
    QTRY_COMPARE(layout.rowCount(QModelIndex()), 4);
    for (const int row : {1, 2}) {
      QCOMPARE(layout
                   .data(layout.index(row),
                         owl::presentation::ui::TileLayout::kIndentRole)
                   .toInt(),
               0);
      QCOMPARE(firstTileWidth(layout, row), 340);
    }
    QCOMPARE(layout
                 .data(layout.index(3),
                       owl::presentation::ui::TileLayout::kIndentRole)
                 .toInt(),
             20);
    layout.setMode(owl::presentation::ui::TileLayout::List);
    QTRY_COMPARE(layout
                     .data(layout.index(1),
                           owl::presentation::ui::TileLayout::kIndentRole)
                     .toInt(),
                 20);
  }

  void listIsOneLinePerItem() {
    owl::presentation::ui::TileLayout layout;
    layout.setMode(owl::presentation::ui::TileLayout::List);
    layout.setModel(itemsOf(&layout, {1.78, 0.56}));
    portrait(layout);
    QTRY_COMPARE(layout.rowCount(QModelIndex()), 2);
    QCOMPARE(
        layout
            .data(layout.index(0), owl::presentation::ui::TileLayout::kKindRole)
            .toInt(),
        static_cast<int>(owl::presentation::ui::TileLayout::Line));
  }

  void nextModeCyclesTheFour() {
    owl::presentation::ui::TileLayout layout;
    QCOMPARE(layout.mode(), owl::presentation::ui::TileLayout::Masonry);
    layout.nextMode();
    QCOMPARE(layout.mode(), owl::presentation::ui::TileLayout::Square);
    layout.nextMode();
    QCOMPARE(layout.mode(), owl::presentation::ui::TileLayout::Double);
    layout.nextMode();
    QCOMPARE(layout.mode(), owl::presentation::ui::TileLayout::List);
    layout.nextMode();
    QCOMPARE(layout.mode(), owl::presentation::ui::TileLayout::Masonry);
  }

  // Until 2026-10-24 the views were Large 0, Medium 1, Small 2, List 3.
  void savedModesOfBeforeAreKept() {
    QSettings settings;
    settings.beginGroup("views");
    const std::initializer_list<
        std::pair<int, owl::presentation::ui::TileLayout::ViewMode>>
        cases{{0, owl::presentation::ui::TileLayout::Masonry},
              {1, owl::presentation::ui::TileLayout::Double},
              {2, owl::presentation::ui::TileLayout::Double},
              {3, owl::presentation::ui::TileLayout::List}};
    for (const auto& [saved, mode] : cases) {
      settings.setValue("test", saved);
      settings.sync();
      owl::presentation::ui::TileLayout layout;
      layout.setSettingsKey("test");
      QCOMPARE(layout.mode(), mode);
    }
  }

  // Square (2026-12-15, the user: "Quadrado é a grade nova recortada todos
  // iguais"): rows of equal squares, as many as fit at 110 or more each.
  void squareRows() {
    owl::presentation::ui::TileLayout layout;
    layout.setMode(owl::presentation::ui::TileLayout::Square);
    layout.setModel(itemsOf(&layout, {1.78, 0.56, 1.0, 1.78, 0.56, 1.0, 2.0}));
    layout.setWidth(360);
    layout.setGap(4);
    QTRY_COMPARE(layout.rowCount(QModelIndex()), 3);
    QCOMPARE(itemsInRow(layout, 0), 3);
    QCOMPARE(itemsInRow(layout, 1), 3);
    QCOMPARE(itemsInRow(layout, 2), 1);
    const int side = (360 - 2 * 4) / 3;
    for (int row = 0; row < 3; ++row) {
      QCOMPARE(firstTileWidth(layout, row), side);
      QCOMPARE(layout
                   .data(layout.index(row),
                         owl::presentation::ui::TileLayout::kRowHeightRole)
                   .toInt(),
               side);
    }
  }

  void squareIsKept() {
    QSettings settings;
    settings.beginGroup("views");
    settings.setValue("test", 6);
    settings.sync();
    owl::presentation::ui::TileLayout layout;
    layout.setSettingsKey("test");
    QCOMPARE(layout.mode(), owl::presentation::ui::TileLayout::Square);
  }
};

QTEST_MAIN(TestTileLayout)
#include "tst_tilelayout.moc"
