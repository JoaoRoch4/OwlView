// SPDX-License-Identifier: BSD-3-Clause

#ifndef HITTEST_H
#define HITTEST_H

#include <qqmlregistration.h>

#include <QObject>
#include <QPointF>
#include <QRectF>
#include <QString>

class QQuickItem;

namespace owl::presentation::ui {

/**
 * Where items lie, for QML that needs it typed: what is under a finger
 * (RailSwipe gives way to For you's sideways rows) and where a panel sits
 * over another (GlassSurface): Item.childAt and mapToItem return types
 * qmllint's compiler can't follow, so the walks are here.
 */
class HitTest : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  /**
   * Whether an item named name is under scene_at (a point in the scene):
   * item itself or a visible child of it at any depth, the topmost at each
   * level.
   */
  Q_INVOKABLE static bool named(QQuickItem* item, QPointF scene_at,
                                const QString& name);

  /**
   * item's bounds in target's coordinates, margin px wider on each side (an
   * empty rectangle when either is null): what of target lies under item and
   * around it, for a glass panel's blur (GlassSurface, its reach), read again
   * each frame while the panel moves.
   */
  Q_INVOKABLE static QRectF rectIn(QQuickItem* item, QQuickItem* target,
                                   qreal margin);
};

}  // namespace owl::presentation::ui

#endif  // HITTEST_H
