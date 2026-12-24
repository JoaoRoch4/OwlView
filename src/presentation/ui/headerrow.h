// SPDX-License-Identifier: BSD-3-Clause

#ifndef HEADERROW_H
#define HEADERROW_H

#include <qqmlregistration.h>

#include <QList>
#include <QPointer>
#include <QQuickItem>

namespace owl::presentation::ui {

/**
 * A drawer header's line of buttons, side by side in the middle, which leaves
 * the camera's hole empty: no button is ever behind it (the user, 2026-12-24:
 * "Não era pra descer, era só pra não ter um ícone ali"). The buttons keep
 * their order, some left of the hole and the rest right of it, against it, and
 * narrow together when a side is short of room; one item, a title, takes
 * what the buttons leave (`stretch`). Hidden items take no place.
 */
class HeaderRow : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  /** Where the hole starts, in the row, and how wide it is; 0: no hole. */
  Q_PROPERTY(qreal holeX READ holeX WRITE setHoleX NOTIFY holeChanged FINAL)
  Q_PROPERTY(qreal holeWidth READ holeWidth WRITE setHoleWidth NOTIFY
                 holeChanged FINAL)
  /** The item that gives way first, down to kLeastTitle. */
  Q_PROPERTY(QQuickItem* stretch READ stretch WRITE setStretch NOTIFY
                 stretchChanged FINAL)

 public:
  static constexpr qreal kLeastTitle = 40;

  /** An item to place: how wide it would be, and whether it gives way. */
  struct Cell {
    qreal width = 0;
    bool stretches = false;
  };
  struct Place {
    qreal x = 0;
    qreal width = 0;
  };
  /** The row's room, and the hole in it (none when hole_width is 0). */
  struct Room {
    qreal width = 0;
    qreal hole_x = 0;
    qreal hole_width = 0;
  };

  /** Where each cell goes, in order. */
  static QList<Place> placesOf(const QList<Cell>& cells, const Room& room);

  explicit HeaderRow(QQuickItem* parent = nullptr);

  qreal holeX() const { return room_.hole_x; }
  void setHoleX(qreal x);
  qreal holeWidth() const { return room_.hole_width; }
  void setHoleWidth(qreal width);
  QQuickItem* stretch() const { return stretch_; }
  void setStretch(QQuickItem* item);

 signals:
  void holeChanged();
  void stretchChanged();

 protected:
  void itemChange(ItemChange change, const ItemChangeData& value) override;
  void geometryChange(const QRectF& now, const QRectF& before) override;
  void updatePolish() override;

 private:
  Room room_;
  QPointer<QQuickItem> stretch_;
};

}  // namespace owl::presentation::ui

#endif  // HEADERROW_H
