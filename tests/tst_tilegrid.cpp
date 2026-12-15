// SPDX-License-Identifier: BSD-3-Clause

#include <QList>
#include <QRect>
#include <QRectF>
#include <QSet>
#include <QSize>
#include <QTest>

#include "owl/external/qt/image/tilegrid.h"

using owl::external::qt::image::TileGrid;
using owl::external::qt::image::TileKey;

namespace {

// The rows of the column-0 tiles in keys, in order.
QList<int> rowsOf(const QList<TileKey>& keys) {
  QList<int> rows;
  for (const TileKey& key : keys) rows.append(key.row);
  return rows;
}

}  // namespace

// owl-stl's TileGrid (owl::qt-image): the levels and tiles of a picture shown
// by blocks of GPU texture (the user, 2026-12-15: "Vai pelo mosaico de
// texturas com o ASTC depois").
class TestTileGrid : public QObject {
  Q_OBJECT

 private slots:
  void levels() {
    const TileGrid grid(QSize(4000, 3000), QSize(720, 1604));
    QCOMPARE(grid.levelCount(), 4);
    QCOMPARE(grid.levelSize(1), QSize(2000, 1500));
    QCOMPARE(grid.levelSize(3), QSize(500, 375));
    QCOMPARE(grid.coarsest(), 3);
  }

  void levelForZoom() {
    const TileGrid grid(QSize(4000, 3000), QSize(720, 1604));
    QCOMPARE(grid.levelFor(1.0), 0);
    QCOMPARE(grid.levelFor(2.0), 0);
    QCOMPARE(grid.levelFor(0.5), 1);
    QCOMPARE(grid.levelFor(0.3), 1);
    QCOMPARE(grid.levelFor(0.18), 2);
    QCOMPARE(grid.levelFor(0.01), 3);
  }

  void tileCountAndEdges() {
    const TileGrid grid(QSize(4000, 3000), QSize(720, 1604));
    const QList<TileKey> all =
        grid.tilesIn(0, QRectF(0, 0, 4000, 3000));
    QCOMPARE(all.size(), 8 * 6);
    QCOMPARE(grid.tileRect({0, 7, 5}), QRect(3584, 2560, 416, 440));
    // A level-1 tile covers twice its pixels of the picture.
    QCOMPARE(grid.tileArea({1, 1, 0}), QRectF(1024, 0, 1024, 1024));
  }

  void smallImageOneLevel() {
    const TileGrid grid(QSize(300, 200), QSize(720, 1604));
    QCOMPARE(grid.levelCount(), 1);
    QCOMPARE(grid.coarsest(), 0);
  }

  void wantedVisibleFirstThenAhead() {
    // 500 px wide: a single column of 512-px tiles.
    const TileGrid grid(QSize(500, 30000), QSize(720, 1604));
    const QList<TileKey> wanted =
        grid.wanted(QRectF(0, 0, 500, 1604), 1.0, QPointF(0, 1));
    QVERIFY(wanted.size() >= 4);
    // The screen's own rows first, in any order among them.
    const QSet<int> first{wanted[0].row, wanted[1].row, wanted[2].row,
                          wanted[3].row};
    QCOMPARE(first, (QSet<int>{0, 1, 2, 3}));
    // Then two screens ahead: down to 1604 + 2 × 1604 = 4812 px, row 9;
    // nothing behind, at the top already.
    QCOMPARE(rowsOf(wanted).last(), 9);
    QCOMPARE(wanted.size(), 10);
    for (const TileKey& key : wanted) {
      QCOMPARE(key.level, 0);
      QCOMPARE(key.column, 0);
    }
  }

  void wantedStillHasNoAhead() {
    const TileGrid grid(QSize(500, 30000), QSize(720, 1604));
    const QList<TileKey> wanted =
        grid.wanted(QRectF(0, 0, 500, 1604), 1.0, QPointF(0, 0));
    QCOMPARE(wanted.size(), 4);
  }

  void wantedBehindIsOneScreen() {
    const TileGrid grid(QSize(500, 30000), QSize(720, 1604));
    // Scrolling down from the middle: two screens ahead, one behind.
    const QList<TileKey> wanted =
        grid.wanted(QRectF(0, 10240, 500, 1604), 1.0, QPointF(0, 1));
    const QList<int> rows = rowsOf(wanted);
    QCOMPARE(*std::min_element(rows.begin(), rows.end()),
             static_cast<int>((10240 - 1604) / 512));
    QCOMPARE(*std::max_element(rows.begin(), rows.end()),
             static_cast<int>((10240 + 3 * 1604 - 1) / 512));
  }
};

QTEST_GUILESS_MAIN(TestTileGrid)
#include "tst_tilegrid.moc"
