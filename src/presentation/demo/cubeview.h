// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUBEVIEW_H
#define CUBEVIEW_H

#include <qqmlregistration.h>

#include <QElapsedTimer>
#include <QQuickFramebufferObject>
#include <QtTypes>

#include "cubeworld.h"

namespace owl::presentation::demo {

/**
 * The demo's picture (CubeWorld), drawn by the app's own OpenGL ES shaders
 * into a texture the scene graph shows: with a depth buffer, which Qt Quick
 * doesn't lend (a piece of confetti is before or behind the cube), and four
 * samples a pixel. It moves while it is on the screen. CubeWindow.qml passes
 * the fingers on.
 *
 * Where the window isn't drawn by GL, or the driver refuses the shaders,
 * broken is true and nothing is drawn.
 */
class CubeView : public QQuickFramebufferObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(bool broken READ broken NOTIFY brokenChanged FINAL)

 public:
  explicit CubeView(QQuickItem* parent = nullptr);

  Renderer* createRenderer() const override;
  bool broken() const { return broken_; }

  /** A finger down, and the last one up. */
  Q_INVOKABLE void grab();
  Q_INVOKABLE void letGo();
  /** The finger moved by (x, y) dp. */
  Q_INVOKABLE void turnBy(qreal x, qreal y);
  /** Two fingers: scale times as far apart, turned by degrees. */
  Q_INVOKABLE void pinchBy(qreal scale, qreal degrees);

  /**
   * The world as it is now, for the renderer: the GUI thread waits
   * meanwhile. refused: the driver's no.
   */
  const CubeWorld& now(bool refused);
  /** The world as it was last drawn. */
  const CubeWorld& world() const { return world_; }

 signals:
  void brokenChanged();

 protected:
  QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData* data) override;

 private:
  /** From the render thread, the GUI thread waiting. */
  void giveUp();

  CubeWorld world_;
  QElapsedTimer clock_;
  bool broken_ = false;
};

}  // namespace owl::presentation::demo

#endif  // CUBEVIEW_H
