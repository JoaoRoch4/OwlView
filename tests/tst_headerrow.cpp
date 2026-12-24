// SPDX-License-Identifier: BSD-3-Clause
// The drawers' line of buttons, which leaves the camera's hole empty
// (HeaderRow, 2026-12-24).

#include <QList>
#include <QString>
#include <QTest>
#include <algorithm>

#include "headerrow.h"

using owl::presentation::ui::HeaderRow;
using Cell = HeaderRow::Cell;
using Place = HeaderRow::Place;

namespace {

QList<Cell> buttons(int count) {
  return QList<Cell>(count, Cell{.width = 32, .stretches = false});
}

/** In order, none over another, none out of the row nor in the hole. */
bool clear(const QList<Place>& places, const HeaderRow::Room& room) {
  qreal end = 0;
  for (const Place& place : places) {
    if (place.x < end - 0.01) return false;
    end = place.x + place.width;
    if (end > room.width + 0.01) return false;
    if (room.hole_width > 0 && place.x < room.hole_x + room.hole_width - 0.01 &&
        end > room.hole_x + 0.01) {
      return false;
    }
  }
  return true;
}

}  // namespace

class TestHeaderRow : public QObject {
  Q_OBJECT

 private slots:
  void inTheMiddleWithNoHole() {
    const HeaderRow::Room room{.width = 336};
    const QList<Place> places = HeaderRow::placesOf(buttons(7), room);
    QCOMPARE(places.size(), 7);
    QCOMPARE(places.first().x, (336.0 - 7 * 32) / 2);
    QCOMPARE(places.last().width, 32.0);
    QVERIFY(clear(places, room));
    // Too many: narrower, over the whole row.
    const QList<Place> many = HeaderRow::placesOf(buttons(12), room);
    QCOMPARE(many.first().x, 0.0);
    QCOMPARE(many.first().width, 28.0);
    QVERIFY(clear(many, room));
  }

  // The Downloads tab's seven on the user's phone, the camera in the middle:
  // none narrower, four and three beside it.
  void aroundTheHole() {
    const HeaderRow::Room room{.width = 336, .hole_x = 150, .hole_width = 36};
    const QList<Place> places = HeaderRow::placesOf(buttons(7), room);
    QVERIFY(clear(places, room));
    for (const Place& place : places) QCOMPARE(place.width, 32.0);
    const auto left = std::ranges::count_if(
        places, [](const Place& place) { return place.x < 150; });
    QVERIFY2(left == 3 || left == 4, qPrintable(QString::number(left)));
    // Any number of them, wherever the hole is.
    for (int count = 0; count <= 12; ++count) {
      for (const qreal x : {-10.0, 0.0, 40.0, 150.0, 300.0, 330.0}) {
        const HeaderRow::Room one{.width = 336, .hole_x = x, .hole_width = 36};
        QVERIFY2(clear(HeaderRow::placesOf(buttons(count), one), one),
                 qPrintable(QStringLiteral("%1 at %2").arg(count).arg(x)));
      }
    }
  }

  // The playlist's: a title among the buttons, cut before they narrow.
  void theTitleGivesWay() {
    QList<Cell> cells = buttons(6);
    cells.insert(1, Cell{.width = 200, .stretches = true});
    const HeaderRow::Room plain{.width = 336};
    const QList<Place> flat = HeaderRow::placesOf(cells, plain);
    QCOMPARE(flat.at(1).width, 336.0 - 6 * 32);
    QVERIFY(clear(flat, plain));
    const HeaderRow::Room room{.width = 336, .hole_x = 150, .hole_width = 36};
    const QList<Place> places = HeaderRow::placesOf(cells, room);
    QVERIFY(clear(places, room));
    QVERIFY(places.at(1).width >= HeaderRow::kLeastTitle);
    QVERIFY(places.at(0).width > 24);
  }
};

QTEST_GUILESS_MAIN(TestHeaderRow)
#include "tst_headerrow.moc"
