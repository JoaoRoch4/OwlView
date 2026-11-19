// SPDX-License-Identifier: BSD-3-Clause

#ifndef HITTEST_H
#define HITTEST_H

#include <qqmlregistration.h>

#include <QObject>
#include <QPointF>
#include <QString>

class QQuickItem;

// What lies under a finger, for QML gestures that give way to another
// (RailSwipe to For you's sideways rows): Item.childAt and mapToItem return
// types qmllint's compiler can't follow, so the walk is here.
class HitTest : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  // Whether an item named name is under scene_at (a point in the scene):
  // item itself or a visible child of it at any depth, the topmost at each
  // level.
  Q_INVOKABLE static bool named(QQuickItem* item, QPointF scene_at,
                                const QString& name);
};

#endif  // HITTEST_H
