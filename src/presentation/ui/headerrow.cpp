// SPDX-License-Identifier: BSD-3-Clause

#include "headerrow.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace owl::presentation::ui {

namespace {

using Cell = HeaderRow::Cell;

/** How cells fit a stretch of the row: what the buttons and the title get. */
struct Fit {
  qreal scale = 1; /**< The buttons' width, against what they would be. */
  qreal title = 0; /**< The title's; 0 without one. */
  qreal used = 0;  /**< All of them together. */
};

Fit fitOf(std::span<const Cell> cells, qreal room) {
  qreal buttons = 0;
  qreal title = 0;
  for (const Cell& cell : cells) {
    (cell.stretches ? title : buttons) += cell.width;
  }
  const qreal least = std::min(title, HeaderRow::kLeastTitle);
  Fit fit;
  if (buttons > 0) {
    fit.scale = std::clamp((room - least) / buttons, 0.0, 1.0);
  } else if (least > room) {
    fit.scale = 0;  // Not even a title: the other side of the hole.
  }
  fit.title = std::clamp(room - buttons * fit.scale, 0.0, title);
  fit.used = buttons * fit.scale + fit.title;
  return fit;
}

/** cells one after another from x, their buttons narrowed by scale. */
void place(std::span<const Cell> cells, qreal x, qreal scale, qreal title,
           QList<HeaderRow::Place>& places) {
  for (const Cell& cell : cells) {
    const qreal width = cell.stretches ? title : cell.width * scale;
    places.append({.x = x, .width = width});
    x += width;
  }
}

}  // namespace

QList<HeaderRow::Place> HeaderRow::placesOf(const QList<Cell>& cells,
                                            const Room& room) {
  QList<Place> places;
  places.reserve(cells.size());
  const std::span<const Cell> all(cells);
  if (room.hole_width <= 0) {
    const Fit fit = fitOf(all, room.width);
    place(all, (room.width - fit.used) / 2, fit.scale, fit.title, places);
    return places;
  }
  const qreal left_room = std::clamp(room.hole_x, 0.0, room.width);
  const qreal right_x =
      std::clamp(room.hole_x + room.hole_width, 0.0, room.width);
  const qreal right_room = room.width - right_x;
  // How many go left of the hole: what narrows the buttons least, then what
  // leaves the title most, then what weighs the same on both sides.
  std::size_t split = 0;
  qreal best_scale = -1;
  qreal best_title = -1;
  qreal best_lean = 0;
  for (std::size_t count = 0; count <= all.size(); ++count) {
    const Fit left = fitOf(all.first(count), left_room);
    const Fit right = fitOf(all.subspan(count), right_room);
    const qreal scale = std::min(left.scale, right.scale);
    const qreal title = left.title + right.title;
    const qreal lean = std::abs(left.used - right.used);
    const bool better =
        scale > best_scale ||
        (scale == best_scale &&
         (title > best_title || (title == best_title && lean < best_lean)));
    if (!better) continue;
    split = count;
    best_scale = scale;
    best_title = title;
    best_lean = lean;
  }
  // The buttons of both sides alike: the tighter side's width.
  const auto widthOf = [best_scale, best_title](std::span<const Cell> side) {
    qreal width = 0;
    for (const Cell& cell : side) {
      width += cell.stretches ? best_title : cell.width * best_scale;
    }
    return width;
  };
  const std::span<const Cell> left = all.first(split);
  place(left, left_room - widthOf(left), best_scale, best_title, places);
  place(all.subspan(split), right_x, best_scale, best_title, places);
  return places;
}

HeaderRow::HeaderRow(QQuickItem* parent) : QQuickItem(parent) {}

void HeaderRow::setHoleX(qreal x) {
  if (x == room_.hole_x) return;
  room_.hole_x = x;
  polish();
  emit holeChanged();
}

void HeaderRow::setHoleWidth(qreal width) {
  if (width == room_.hole_width) return;
  room_.hole_width = width;
  polish();
  emit holeChanged();
}

void HeaderRow::setStretch(QQuickItem* item) {
  if (item == stretch_) return;
  stretch_ = item;
  polish();
  emit stretchChanged();
}

void HeaderRow::itemChange(ItemChange change, const ItemChangeData& value) {
  if (change == ItemChildAddedChange) {
    // What a button is wide, and whether it shows.
    connect(value.item, &QQuickItem::implicitWidthChanged, this,
            &QQuickItem::polish);
    connect(value.item, &QQuickItem::visibleChanged, this, &QQuickItem::polish);
    polish();
  } else if (change == ItemChildRemovedChange) {
    disconnect(value.item, nullptr, this, nullptr);
    polish();
  }
  QQuickItem::itemChange(change, value);
}

void HeaderRow::geometryChange(const QRectF& now, const QRectF& before) {
  QQuickItem::geometryChange(now, before);
  if (now.size() != before.size()) polish();
}

void HeaderRow::updatePolish() {
  QList<QQuickItem*> items;
  QList<Cell> cells;
  for (QQuickItem* item : childItems()) {
    // Not a Repeater either: it is an item, with no width.
    if (!item->isVisible() || item->implicitWidth() <= 0) continue;
    items.append(item);
    cells.append(
        {.width = item->implicitWidth(), .stretches = item == stretch_});
  }
  room_.width = width();
  const QList<Place> places = placesOf(cells, room_);
  for (qsizetype i = 0; i < items.size(); ++i) {
    QQuickItem* item = items.at(i);
    item->setWidth(places.at(i).width);
    item->setPosition(
        {places.at(i).x, std::round((height() - item->height()) / 2)});
  }
}

}  // namespace owl::presentation::ui

#include "moc_headerrow.cpp"  // IWYU pragma: keep
