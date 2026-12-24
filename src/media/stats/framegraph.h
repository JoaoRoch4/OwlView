// SPDX-License-Identifier: BSD-3-Clause

#ifndef FRAMEGRAPH_H
#define FRAMEGRAPH_H

#include <qqmlregistration.h>

#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRectF>
#include <QtTypes>

#include "drawwindows.h"
#include "videostats.h"

namespace owl::media::stats {

/**
 * The live statistics' ground and, inside graphArea, their graph, both drawn
 * by one GLES shader of the app's own, straight into the window (no texture
 * in between; the user, 2026-12-24: "usa o GLEs para criar um modal na janela
 * de vídeo"): a bar per frame of the video, as tall as the frame stayed on
 * the screen (framegraph.frag.gles).
 *
 * The render thread reads the frames itself as it draws, so the graph moves
 * with the video and costs the GUI thread nothing. Where the window isn't
 * drawn by GL, or the driver refuses the shader, drawn is false and the QML
 * shows a plain ground without the graph.
 *
 * Never inside an item with a layer: Qt then draws it upside down.
 */
class FrameGraph : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(owl::media::stats::VideoStats* stats READ stats WRITE setStats
                 NOTIFY statsChanged FINAL)
  /** Its colours and its shape. */
  Q_PROPERTY(owl::presentation::style::DrawStats* draw READ draw WRITE setDraw
                 NOTIFY drawChanged FINAL)
  /** The graph's place in the item; empty for the ground alone. */
  Q_PROPERTY(QRectF graphArea READ graphArea WRITE setGraphArea NOTIFY
                 graphAreaChanged FINAL)
  Q_PROPERTY(bool drawn READ drawn NOTIFY drawnChanged FINAL)

 public:
  explicit FrameGraph(QQuickItem* parent = nullptr);

  VideoStats* stats() const { return stats_; }
  void setStats(VideoStats* stats);
  owl::presentation::style::DrawStats* draw() const { return draw_; }
  void setDraw(owl::presentation::style::DrawStats* draw);
  QRectF graphArea() const { return graph_area_; }
  void setGraphArea(const QRectF& area);
  bool drawn() const { return drawn_; }

 signals:
  void statsChanged();
  void drawChanged();
  void graphAreaChanged();
  void drawnChanged();

 protected:
  QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData* data) override;
  void itemChange(ItemChange change, const ItemChangeData& value) override;

 private:
  /** Whether this window is drawn by GL, as far as it knows yet. */
  void findOut();

  QPointer<VideoStats> stats_;
  QPointer<owl::presentation::style::DrawStats> draw_;
  QRectF graph_area_;
  bool drawn_ = false;
  bool refused_ = false; /**< The driver's no: not asked again. */
};

}  // namespace owl::media::stats

#endif  // FRAMEGRAPH_H
