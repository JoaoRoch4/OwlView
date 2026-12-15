// SPDX-License-Identifier: BSD-3-Clause

#include <QRectF>
#include <QSignalSpy>
#include <QSizeF>
#include <QTest>

#include "masonrylayout.h"

namespace {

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
    layout.setStream(&stream);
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
    layout.setStream(&stream);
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

  // With a count every picture is whole: a strip isn't cropped, and one
  // taller than fitHeight is that tall, narrower, in its column's middle
  // (the user's request, 2026-12-05: one column "não está aparecendo
  // inteira"). Since 2026-12-15 Masonry keeps a strip whole too.
  void wholePicturesFitTheScreen() {
    owl::library::home::HomeStream stream;
    // A strip (1:5), an upright video (9:16), a wide one (2:1).
    stream.setItems(media(3, [](int n) {
      return n == 0 ? 0.2 : n == 1 ? 9.0 / 16.0 : 2.0;
    }));
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(300);
    layout.setViewportHeight(100000);
    layout.setStream(&stream);
    QCOMPARE(layout.columns(), 2);  // Masonry: two of 140 in 300.
    // Masonry keeps a comic whole too (2026-12-15, the user: "o quadrinho
    // ainda aparece comprimido, ele nao aparece inteiro"): 147 wide, 735 tall.
    QCOMPARE(rectOf(layout, 0).height(), 147.0 * 5);
    layout.setFitHeight(400);
    QCOMPARE(rectOf(layout, 0), QRectF(33.5, 0, 80, 400));
    layout.setFitHeight(0);
    layout.setFixedColumns(1);
    QCOMPARE(rectOf(layout, 0), QRectF(0, 0, 300, 1500));
    layout.setFitHeight(400);
    QCOMPARE(rectOf(layout, 0), QRectF(110, 0, 80, 400));
    QCOMPARE(rectOf(layout, 1), QRectF(37.5, 406, 225, 400));
    QCOMPARE(rectOf(layout, 2), QRectF(0, 812, 300, 150));
    QCOMPARE(layout.contentHeight(), 962.0);
  }

  // A tile's size alone: an unknown shape is a video's usual.
  void tileSizes() {
    using owl::presentation::ui::MasonryLayout;
    QCOMPARE(MasonryLayout::tileSize(160, 0, 0), QSizeF(160, 90));
    QCOMPARE(MasonryLayout::tileSize(100, 0.1, 0), QSizeF(100, 1000));
    QCOMPARE(MasonryLayout::tileSize(100, 0.1, 500), QSizeF(50, 500));
  }

  // A page more is placed after the rest: what showed doesn't move.
  void aPageMoreMovesNothing() {
    owl::library::home::HomeStream stream;
    stream.setItems(media(40, [](int) { return 1.0; }));
    owl::presentation::ui::MasonryLayout layout;
    layout.setWidth(206);
    layout.setViewportHeight(100000);
    layout.setStream(&stream);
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
    layout.setStream(&stream);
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
    layout.setStream(&stream);
    QCOMPARE(rectOf(layout, 2).y(), 1200.0);
    QCOMPARE(layout.postStart(0, 1), 500.0);
    QCOMPARE(layout.postStart(700, -1), 500.0);
    QCOMPARE(layout.postStart(500, -1), 0.0);
    QCOMPARE(layout.postStart(500.5, -1), 0.0);  // Just under its start.
    QCOMPARE(layout.postStart(1200, 1), -1.0);
    QCOMPARE(layout.postStart(0, -1), -1.0);
  }
};

QTEST_MAIN(TestMasonryLayout)
#include "tst_masonrylayout.moc"
