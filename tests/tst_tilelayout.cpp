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

int itemsInRow(const TileLayout& layout, int row) {
  const auto* tiles = qobject_cast<const QAbstractItemModel*>(
      layout.data(layout.index(row), TileLayout::kTilesRole).value<QObject*>());
  return tiles ? tiles->rowCount(QModelIndex()) : -1;
}

// A phone in portrait: the drawer's width less its padding.
void portrait(TileLayout& layout) {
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
    TileLayout layout;
    layout.setMode(TileLayout::Double);
    // Tall pictures would fit five to a row at the old Small height.
    layout.setModel(
        itemsOf(&layout, {0.56, 0.56, 0.56, 0.56, 0.56, 1.78, 1.78}));
    portrait(layout);
    QTRY_COMPARE(layout.rowCount(QModelIndex()), 4);
    for (int row = 0; row < 3; ++row) QCOMPARE(itemsInRow(layout, row), 2);
    QCOMPARE(itemsInRow(layout, 3), 1);
  }

  void masonryRowsHoldAtMostTwo() {
    TileLayout layout;  // Masonry, as in landscape: rows, not the feed.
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
    TileLayout layout;
    layout.setFeed(true);
    layout.setModel(itemsOf(&layout, {1.78, 0.56, 1.0}));
    portrait(layout);
    QTRY_COMPARE(layout.rowCount(QModelIndex()), 3);
    for (int row = 0; row < 3; ++row) QCOMPARE(itemsInRow(layout, row), 1);
  }

  void listIsOneLinePerItem() {
    TileLayout layout;
    layout.setMode(TileLayout::List);
    layout.setModel(itemsOf(&layout, {1.78, 0.56}));
    portrait(layout);
    QTRY_COMPARE(layout.rowCount(QModelIndex()), 2);
    QCOMPARE(layout.data(layout.index(0), TileLayout::kKindRole).toInt(),
             static_cast<int>(TileLayout::Line));
  }

  void nextModeCyclesTheThree() {
    TileLayout layout;
    QCOMPARE(layout.mode(), TileLayout::Masonry);
    layout.nextMode();
    QCOMPARE(layout.mode(), TileLayout::Double);
    layout.nextMode();
    QCOMPARE(layout.mode(), TileLayout::List);
    layout.nextMode();
    QCOMPARE(layout.mode(), TileLayout::Masonry);
  }

  // Until 2026-10-24 the views were Large 0, Medium 1, Small 2, List 3.
  void savedModesOfBeforeAreKept() {
    QSettings settings;
    settings.beginGroup("views");
    const std::initializer_list<std::pair<int, TileLayout::ViewMode>> cases{
        {0, TileLayout::Masonry},
        {1, TileLayout::Double},
        {2, TileLayout::Double},
        {3, TileLayout::List}};
    for (const auto& [saved, mode] : cases) {
      settings.setValue("test", saved);
      settings.sync();
      TileLayout layout;
      layout.setSettingsKey("test");
      QCOMPARE(layout.mode(), mode);
    }
  }
};

QTEST_MAIN(TestTileLayout)
#include "tst_tilelayout.moc"
