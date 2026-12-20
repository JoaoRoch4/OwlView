// SPDX-License-Identifier: BSD-3-Clause

#include <QRectF>
#include <QSignalSpy>
#include <QSizeF>
#include <QStandardItemModel>
#include <QTest>

#include "homestream.h"
#include "masonrylayout.h"
#include "reorderable.h"

namespace {

// The roles a drawer's list gives the masonry (TileLayout reads the same).
enum ListRole {
  kAspect = Qt::UserRole + 1,
  kIsFolder,
  kDepth,
};

// A drawer's list: items named n0, n1, … of the shape aspect(n); a folder
// where folder(n) holds, at depth(n).
class ListModel : public QStandardItemModel {
 public:
  ListModel() {
    setItemRoleNames({{Qt::DisplayRole, "name"},
                      {kAspect, "aspect"},
                      {kIsFolder, "isFolder"},
                      {kDepth, "depth"}});
  }

  void add(double aspect, bool folder = false, int depth = 0) {
    auto* item = new QStandardItem(QStringLiteral("n%1").arg(rowCount()));
    item->setData(aspect, kAspect);
    item->setData(folder, kIsFolder);
    item->setData(depth, kDepth);
    appendRow(item);
  }
};

// A list the user orders (a playlist): what the masonry asked it to move.
class OrderedList : public ListModel, public owl::library::Reorderable {
  Q_OBJECT
  Q_INTERFACES(owl::library::Reorderable)

 public:
  bool can = true;
  QList<QPair<int, int>> moves;

  bool canReorder() const override { return can; }
  void move(int from, int to) override { moves.append({from, to}); }
};

// count media, each of the shape aspect(n).
template <typename Aspect>
QList<owl::library::home::HomeItem> media(int count, Aspect aspect) {
  QList<owl::library::home::HomeItem> items;
  for (int n = 0; n < count; ++n) {
    owl::library::home::HomeItem item;
    item.source = QUrl::fromLocalFile(QStringLiteral("/s/%1.jpg").arg(n));
    item.aspect = aspect(n);
    items.append(item);
  }
  return items;
}

// The rect of the tile showing source row source_row, among the rows held.
QRectF rectOfSource(const owl::presentation::ui::MasonryLayout& layout,
                    int source_row);

QRectF rectOf(const owl::presentation::ui::MasonryLayout& layout, int row) {
  const QModelIndex at = layout.index(row);
  return {layout.data(at, owl::presentation::ui::MasonryLayout::kTileXRole)
              .toReal(),
          layout.data(at, owl::presentation::ui::MasonryLayout::kTileYRole)
              .toReal(),
          layout.data(at, owl::presentation::ui::MasonryLayout::kTileWidthRole)
              .toReal(),
          layout.data(at, owl::presentation::ui::MasonryLayout::kTileHeightRole)
              .toReal()};
}

QRectF rectOfSource(const owl::presentation::ui::MasonryLayout& layout,
                    int source_row) {
  for (int row = 0; row < layout.rowCount({}); ++row) {
    if (layout
            .data(layout.index(row),
                  owl::presentation::ui::MasonryLayout::kSourceRowRole)
            .toInt() == source_row) {
      return rectOf(layout, row);
    }
  }
  return {};
}

}  // namespace

class TestMasonryLayout : public QObject {
  Q_OBJECT

 private slots:
  // As many columns of the least width as fit, one at least.
  void columnsByWidth() {
    QCOMPARE(owl::presentation::ui::MasonryLayout::columnsFor(292, 140, 6), 2);
    QCOMPARE(owl::presentation::ui::MasonryLayout::columnsFor(286, 140, 6), 2);
    QCOMPARE(owl::presentation::ui::MasonryLayout::columnsFor(285, 140, 6), 1);
    QCOMPARE(owl::presentation::ui::MasonryLayout::columnsFor(740, 140, 6), 5);
    QCOMPARE(owl::presentation::ui::MasonryLayout::columnsFor(50, 140, 6), 1);
  }

  // Each picture whole at its shape, the next in the shortest column.
  void shortestColumnFirst() {
    owl::library::home::HomeStream stream;
    // A tall one, then two wide ones: both go beside it, under each other.
    stream.setItems(media(3, [](int n) { return n == 0 ? 0.5 : 2.0; }));
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(206);  // Two columns of 100, 6 between.
    layout.setMinColumnWidth(100);
    layout.setViewportHeight(1000);
    layout.setModel(&stream);
    QCOMPARE(layout.columns(), 2);
    QCOMPARE(layout.rowCount({}), 3);
    QCOMPARE(rectOf(layout, 0), QRectF(0, 0, 100, 200));
    QCOMPARE(rectOf(layout, 1), QRectF(106, 0, 100, 50));
    QCOMPARE(rectOf(layout, 2), QRectF(106, 56, 100, 50));
    QCOMPARE(layout.contentHeight(), 200.0);
  }

  // One column and Two columns (2026-12-05): exactly that many on any
  // width, never by the least width; 0 is Masonry's as many as fit.
  void fixedColumnCount() {
    owl::library::home::HomeStream stream;
    stream.setItems(media(4, [](int) { return 1.0; }));
    owl::presentation::ui::MasonryLayout layout;
    layout.setViewportHeight(100000);
    layout.setModel(&stream);
    layout.setFixedColumns(1);
    for (const qreal width : {300.0, 740.0, 1400.0}) {
      layout.setWidth(width);
      QCOMPARE(layout.columns(), 1);
      QCOMPARE(rectOf(layout, 0).width(), width);
    }
    layout.setFixedColumns(2);
    for (const qreal width : {206.0, 740.0}) {
      layout.setWidth(width);
      QCOMPARE(layout.columns(), 2);
      QCOMPARE(rectOf(layout, 0).width(), (width - 6) / 2);
      QCOMPARE(rectOf(layout, 1).x(), (width - 6) / 2 + 6);
    }
    layout.setFixedColumns(0);
    layout.setWidth(740);
    QCOMPARE(layout.columns(), 5);
  }

  // On its side, Auto shows one picture at a time, whole and as wide as
  // the screen; a count set in the menu still holds (the user, 2026-12-16:
  // "Põe na horizontal a imagem inteira, ampliando. Aí 2 colunas, se você
  // setar 2 colunas").
  void autoIsOneColumnOnItsSide() {
    owl::library::home::HomeStream stream;
    stream.setItems(media(4, [](int) { return 1.5; }));
    owl::presentation::ui::MasonryLayout layout;
    layout.setModel(&stream);
    layout.setWidth(800);
    layout.setViewportHeight(360);
    QCOMPARE(layout.columns(), 1);
    QCOMPARE(rectOf(layout, 0), QRectF(0, 0, 800, 800 / 1.5));
    layout.setFixedColumns(2);
    QCOMPARE(layout.columns(), 2);
    layout.setFixedColumns(0);
    QCOMPARE(layout.columns(), 1);
    // Upright again: as many as fit.
    layout.setViewportHeight(1600);
    QCOMPARE(layout.columns(), 5);
    // And on its side once more, without a new width.
    layout.setViewportHeight(360);
    QCOMPARE(layout.columns(), 1);
  }

  // Every picture is whole and as wide as its column, on any screen: a
  // strip isn't cropped, and a tall one isn't narrowed to fit the screen
  // (the user's requests, 2026-12-15: "o quadrinho ainda aparece
  // comprimido, ele nao aparece inteiro"; 2026-12-16: "faz as imagens irem
  // de uma ponta a outra, tanto na vertical quanto na horizontal, sem
  // barra na lateral").
  void wholePicturesFillTheirColumn() {
    owl::library::home::HomeStream stream;
    // A strip (1:5), an upright video (9:16), a wide one (2:1).
    stream.setItems(media(3, [](int n) {
      return n == 0 ? 0.2 : n == 1 ? 9.0 / 16.0 : 2.0;
    }));
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(300);
    layout.setViewportHeight(100000);
    layout.setModel(&stream);
    QCOMPARE(layout.columns(), 2);  // Masonry: two of 140 in 300.
    QCOMPARE(rectOf(layout, 0), QRectF(0, 0, 147, 147.0 * 5));
    layout.setFixedColumns(1);
    const qreal tall = 300 * 16.0 / 9.0;
    QCOMPARE(rectOf(layout, 0), QRectF(0, 0, 300, 1500));
    QCOMPARE(rectOf(layout, 1), QRectF(0, 1506, 300, tall));
    QCOMPARE(rectOf(layout, 2), QRectF(0, 1512 + tall, 300, 150));
    // On its side, the screen's whole width.
    layout.setWidth(800);
    QCOMPARE(rectOf(layout, 1), QRectF(0, 4006, 800, 800 * 16.0 / 9.0));
  }

  // A tile's size alone: an unknown shape is a video's usual.
  void tileSizes() {
    using owl::presentation::ui::MasonryLayout;
    QCOMPARE(MasonryLayout::tileSize(160, 0), QSizeF(160, 90));
    QCOMPARE(MasonryLayout::tileSize(100, 0.1), QSizeF(100, 1000));
  }

  // A page more is placed after the rest: what showed doesn't move.
  void aPageMoreMovesNothing() {
    owl::library::home::HomeStream stream;
    stream.setItems(media(40, [](int) { return 1.0; }));
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(206);
    layout.setViewportHeight(100000);
    layout.setModel(&stream);
    const QRectF first = rectOf(layout, 5);
    QSignalSpy reset(&layout, &QAbstractItemModel::modelReset);
    stream.more();
    QCOMPARE(layout.rowCount({}), 40);
    QCOMPARE(rectOf(layout, 5), first);
    QCOMPARE(reset.count(), 0);
  }

  // Only the tiles near the viewport are rows: a screen either side.
  void onlyNearTheViewport() {
    owl::library::home::HomeStream stream;
    QList<owl::library::home::HomeItem> items =
        media(24, [](int) { return 1.0; });
    stream.setItems(items);
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(100);  // One column of 100: tile n at y = 106 n.
    layout.setViewportHeight(212);
    layout.setModel(&stream);
    // From -212 to 424: tiles 0 to 4.
    QCOMPARE(layout.rowCount({}), 5);
    layout.setViewportY(1060);  // From 848 to 1484: tiles 8 to 14.
    QCOMPARE(layout.rowCount({}), 7);
    QCOMPARE(rectOf(layout, 0).y(), 8 * 106.0);
    // A shape learnt moves the tiles after it: tile 0 is 200 tall, so tile
    // n is at 206 + 106 (n - 1), and the first near is tile 7.
    items[0].aspect = 0.5;
    stream.setItems(items);
    QCOMPARE(rectOf(layout, 0).y(), 206 + 6 * 106.0);
  }

  // The feed's ‹ and › (the Image Board Helper's jumpPost): the next post
  // starts below the edge, the previous above it, so inside a long post ‹
  // goes to its own start, and at its start to the one before.
  void postStartInsideAndAtStart() {
    owl::library::home::HomeStream stream;
    // One column of 100: heights 494, 694 and 300, 6 between, so the tops
    // are 0, 500 and 1200.
    stream.setItems(media(3, [](int n) {
      return n == 0 ? 100.0 / 494 : n == 1 ? 100.0 / 694 : 100.0 / 300;
    }));
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(100);
    layout.setFixedColumns(1);
    layout.setViewportHeight(100000);
    layout.setModel(&stream);
    QCOMPARE(rectOf(layout, 2).y(), 1200.0);
    QCOMPARE(layout.postStart(0, 1), 500.0);
    QCOMPARE(layout.postStart(700, -1), 500.0);
    QCOMPARE(layout.postStart(500, -1), 0.0);
    QCOMPARE(layout.postStart(500.5, -1), 0.0);  // Just under its start.
    QCOMPARE(layout.postStart(1200, 1), -1.0);
    QCOMPARE(layout.postStart(0, -1), -1.0);
  }
  // Any list with an aspect role, as the drawers' (2026-12-16, the user:
  // "uma classe universal para o mosaico e aplica em tudo"): its own roles
  // passed on, with the tile's place and its source row.
  void anyListWithAnAspect() {
    ListModel list;
    list.add(0.5);
    list.add(2.0);
    list.add(2.0);
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(206);
    layout.setMinColumnWidth(100);
    layout.setViewportHeight(1000);
    layout.setModel(&list);
    QCOMPARE(layout.rowCount({}), 3);
    QCOMPARE(rectOf(layout, 0), QRectF(0, 0, 100, 200));
    QCOMPARE(rectOf(layout, 2), QRectF(106, 56, 100, 50));
    const QHash<int, QByteArray> names = layout.roleNames();
    QVERIFY(names.values().contains("name"));
    QVERIFY(names.values().contains("tileX"));
    QVERIFY(names.values().contains("sourceRow"));
    QCOMPARE(layout.data(layout.index(1), Qt::DisplayRole).toString(),
             QStringLiteral("n1"));
    QCOMPARE(layout
                 .data(layout.index(2),
                       owl::presentation::ui::MasonryLayout::kSourceRowRole)
                 .toInt(),
             2);
    // A row added to the list is placed after the rest.
    list.add(1.0);
    QCOMPARE(layout.rowCount({}), 4);
    QCOMPARE(rectOfSource(layout, 3), QRectF(106, 112, 100, 100));
  }

  // The file browser's folders are bands across the whole width, moved in
  // by their depth; the files after one start the masonry again under it.
  void foldersAreBandsAcross() {
    ListModel list;
    list.add(0, true, 0);  // A folder.
    list.add(1.0);
    list.add(2.0);
    list.add(0, true, 1);  // A folder in it.
    list.add(1.0, false, 1);
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(206);
    layout.setMinColumnWidth(100);
    layout.setHeaderHeight(40);
    layout.setIndent(10);
    layout.setViewportHeight(1000);
    layout.setModel(&list);
    QCOMPARE(rectOfSource(layout, 0), QRectF(0, 0, 206, 40));
    QCOMPARE(rectOfSource(layout, 1), QRectF(0, 46, 100, 100));
    QCOMPARE(rectOfSource(layout, 2), QRectF(106, 46, 100, 50));
    // Under the taller column.
    QCOMPARE(rectOfSource(layout, 3), QRectF(10, 152, 196, 40));
    QCOMPARE(rectOfSource(layout, 4), QRectF(0, 198, 100, 100));
    QCOMPARE(layout.contentHeight(), 298.0);
    const QModelIndex band = layout.index(0);
    QVERIFY(layout.data(band, owl::presentation::ui::MasonryLayout::kHeaderRole)
                .toBool());
    QVERIFY(!layout
                 .data(layout.index(1),
                       owl::presentation::ui::MasonryLayout::kHeaderRole)
                 .toBool());
  }

  // The reordering is the masonry's (the user, 2026-12-16: "implementar o
  // reordenamento na própria classe do mosaico"): while the finger drags,
  // the item takes the place of the tile under it and the rest move; on
  // release the list is asked to move it, through the delegate.
  void dragMovesThePlaceThenTheList() {
    OrderedList list;
    for (int n = 0; n < 4; ++n) list.add(1.0);
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(100);  // One column: tile n at y = 106 n.
    layout.setViewportHeight(1000);
    layout.setModel(&list);
    QVERIFY(layout.canReorder());
    QVERIFY(layout.beginDrag(0));
    QCOMPARE(layout.draggedRow(), 0);
    layout.dragTo(50, 262);  // Over tile 2.
    QCOMPARE(rectOfSource(layout, 0).y(), 212.0);
    QCOMPARE(rectOfSource(layout, 1).y(), 0.0);
    QCOMPARE(rectOfSource(layout, 2).y(), 106.0);
    QVERIFY(list.moves.isEmpty());
    layout.endDrag();
    QCOMPARE(list.moves, (QList<QPair<int, int>>{{0, 2}}));
    QCOMPARE(layout.draggedRow(), -1);
    // The list didn't move (this one only records): back in its order.
    QCOMPARE(rectOfSource(layout, 0).y(), 0.0);
  }

  // A drag let go of elsewhere: nothing asked of the list, the order back.
  void cancelledDragMovesNothing() {
    OrderedList list;
    for (int n = 0; n < 4; ++n) list.add(1.0);
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(100);
    layout.setViewportHeight(1000);
    layout.setModel(&list);
    QVERIFY(layout.beginDrag(1));
    layout.dragTo(50, 340);  // Over tile 3.
    QCOMPARE(rectOfSource(layout, 1).y(), 318.0);
    layout.cancelDrag();
    QVERIFY(list.moves.isEmpty());
    QCOMPARE(rectOfSource(layout, 1).y(), 106.0);
    // Dropped where it started: nothing to move either.
    QVERIFY(layout.beginDrag(1));
    layout.dragTo(50, 150);
    layout.endDrag();
    QVERIFY(list.moves.isEmpty());
  }

  // No drag on a list the user can't order, or while it can't (a search).
  void noDragWithoutAnOrder() {
    ListModel plain;
    plain.add(1.0);
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(100);
    layout.setViewportHeight(1000);
    layout.setModel(&plain);
    QVERIFY(!layout.canReorder());
    QVERIFY(!layout.beginDrag(0));
    OrderedList list;
    list.add(1.0);
    list.can = false;
    layout.setModel(&list);
    QVERIFY(!layout.canReorder());
    QVERIFY(!layout.beginDrag(0));
    QCOMPARE(layout.draggedRow(), -1);
  }

  // Where a drawer stands, by item: the first one at the top, and the
  // place of one.
  void placeByItem() {
    ListModel list;
    for (int n = 0; n < 6; ++n) list.add(1.0);
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(100);
    layout.setViewportHeight(1000);
    layout.setModel(&list);
    QCOMPARE(layout.yOf(3), 318.0);
    QCOMPARE(layout.yOf(9), -1.0);
    QCOMPARE(layout.sourceRowAt(0), 0);
    QCOMPARE(layout.sourceRowAt(300), 2);  // Tile 2 ends at 312.
    QCOMPARE(layout.sourceRowAt(313), 3);  // In the gap: the next.
    QCOMPARE(layout.sourceRowAt(5000), -1);
  }

  // Off while its drawer is closed: no rows; on again, laid out at once.
  void inactiveHoldsNothing() {
    ListModel list;
    for (int n = 0; n < 3; ++n) list.add(1.0);
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(100);
    layout.setViewportHeight(1000);
    layout.setActive(false);
    layout.setModel(&list);
    QCOMPARE(layout.rowCount({}), 0);
    list.add(1.0);
    QCOMPARE(layout.rowCount({}), 0);
    layout.setActive(true);
    QCOMPARE(layout.rowCount({}), 4);
    QCOMPARE(rectOfSource(layout, 3).y(), 318.0);
  }
  // A drawer's delegates get what a TileView's row gives them (the list's
  // roles, tileWidth, tileHeight, sourceRow, showDuration), from a model
  // of the one tile: the same delegates serve both views.
  void eachTileIsAModelOfOne() {
    ListModel list;
    list.add(1.0);
    list.add(1.0);
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(100);
    layout.setViewportHeight(1000);
    layout.setModel(&list);
    auto* tile = qobject_cast<owl::presentation::ui::MasonryTile*>(
        layout
            .data(layout.index(1),
                  owl::presentation::ui::MasonryLayout::kTileRole)
            .value<QObject*>());
    QVERIFY(tile != nullptr);
    QCOMPARE(tile->rowCount({}), 1);
    const QHash<int, QByteArray> names = tile->roleNames();
    const auto role = [&names](const char* name) {
      return names.key(QByteArray(name), -1);
    };
    const QModelIndex at = tile->index(0);
    QCOMPARE(tile->data(at, role("tileWidth")).toInt(), 100);
    QCOMPARE(tile->data(at, role("tileHeight")).toInt(), 100);
    QCOMPARE(tile->data(at, role("sourceRow")).toInt(), 1);
    QCOMPARE(tile->data(at, role("showDuration")).toBool(), false);
    QCOMPARE(tile->data(at, role("name")).toString(), QStringLiteral("n1"));
    // Wider: its place says so.
    QSignalSpy changed(tile, &QAbstractItemModel::dataChanged);
    layout.setWidth(200);
    QVERIFY(changed.count() > 0);
    QCOMPARE(tile->data(at, role("tileWidth")).toInt(), 200);
    QCOMPARE(tile->data(at, role("showDuration")).toBool(), true);
  }
};

QTEST_MAIN(TestMasonryLayout)
#include "tst_masonrylayout.moc"
