// SPDX-License-Identifier: BSD-3-Clause

#include <QSignalSpy>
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
};

QTEST_MAIN(TestMasonryLayout)
#include "tst_masonrylayout.moc"
