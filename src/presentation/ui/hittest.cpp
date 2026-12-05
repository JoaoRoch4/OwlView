// SPDX-License-Identifier: BSD-3-Clause

#include "hittest.h"

#include <QQuickItem>

namespace owl::presentation::ui {

bool HitTest::named(QQuickItem* item, QPointF scene_at, const QString& name) {
  if (item == nullptr) return false;
  QPointF at = item->mapFromScene(scene_at);
  while (item != nullptr) {
    if (item->objectName() == name) return true;
    QQuickItem* child = item->childAt(at.x(), at.y());
    if (child == nullptr) return false;
    at = item->mapToItem(child, at);
    item = child;
  }
  return false;
}

QRectF HitTest::rectIn(QQuickItem* item, QQuickItem* target, qreal margin) {
  if (item == nullptr || target == nullptr) return {};
  return item->mapRectToItem(
      target, item->boundingRect().adjusted(-margin, -margin, margin, margin));
}

}  // namespace owl::presentation::ui

#include "moc_hittest.cpp"  // IWYU pragma: keep
