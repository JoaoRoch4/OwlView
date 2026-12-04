// SPDX-License-Identifier: BSD-3-Clause

#ifndef MASONRYLAYOUT_H
#define MASONRYLAYOUT_H

#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QPointer>
#include <QRectF>
#include <vector>

#include "homestream.h"

namespace owl::presentation::ui {

/**
 * The Image Board Helper's masonry (its feed's "Masonry (whole images)",
 * the user's request, 2026-10-25) for a HomeStream: columns at least
 * minColumnWidth wide with gap between them, each picture whole at its own
 * shape, the next one in the shortest column (the IBH's CSS columns run
 * down each column, which a list that grows at its end can't keep without
 * moving what shows). It lays out every entry the stream shows, but as a
 * model it holds only those near the viewport (viewportY, viewportHeight,
 * a screen either side), so a list of thousands makes a few dozen
 * delegates; the roles are the entry (item) and its place (tileX, tileY,
 * tileWidth, tileHeight).
 */
class MasonryLayout : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(owl::library::home::HomeStream* stream READ stream WRITE setStream
                 NOTIFY streamChanged FINAL)
  Q_PROPERTY(qreal width READ width WRITE setWidth NOTIFY layoutChanged FINAL)
  Q_PROPERTY(qreal minColumnWidth READ minColumnWidth WRITE setMinColumnWidth
                 NOTIFY layoutChanged FINAL)
  Q_PROPERTY(qreal gap READ gap WRITE setGap NOTIFY layoutChanged FINAL)
  Q_PROPERTY(qreal viewportY READ viewportY WRITE setViewportY NOTIFY
                 viewportChanged FINAL)
  Q_PROPERTY(qreal viewportHeight READ viewportHeight WRITE setViewportHeight
                 NOTIFY viewportChanged FINAL)
  /** The columns' total height, the tallest one's. */
  Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY layoutChanged FINAL)
  Q_PROPERTY(int columns READ columns NOTIFY layoutChanged FINAL)

 public:
  enum Role {
    kItemRole = Qt::UserRole + 1,
    kTileXRole,
    kTileYRole,
    kTileWidthRole,
    kTileHeightRole,
  };

  /** An entry whose shape isn't known yet: a video's usual. */
  static constexpr double kDefaultAspect = 16.0 / 9.0;

  explicit MasonryLayout(QObject* parent = nullptr);

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  owl::library::home::HomeStream* stream() const { return stream_; }
  void setStream(owl::library::home::HomeStream* stream);
  qreal width() const { return width_; }
  void setWidth(qreal width);
  qreal minColumnWidth() const { return min_column_width_; }
  void setMinColumnWidth(qreal width);
  qreal gap() const { return gap_; }
  void setGap(qreal gap);
  qreal viewportY() const { return viewport_y_; }
  void setViewportY(qreal y);
  qreal viewportHeight() const { return viewport_height_; }
  void setViewportHeight(qreal height);
  qreal contentHeight() const { return content_height_; }
  int columns() const { return columns_; }

  /**
   * How many columns of at least min_width (with gap between) fit in width;
   * one at least.
   */
  static int columnsFor(qreal width, qreal min_width, qreal gap);

 signals:
  void streamChanged();
  void layoutChanged();
  void viewportChanged();

 private:
  /** Every entry placed again (another width, shapes learnt, a reset). */
  void relayout();
  /** The entries from first on placed after those before them (a page more). */
  void place(int first);
  /** The model's rows: the stream's entries near the viewport, in order. */
  void updateVisible();
  /** A tile's place changed: the rows showing them, told. */
  void placesChanged();
  owl::library::home::HomeItem itemAt(int source_row) const;

  QPointer<owl::library::home::HomeStream> stream_;
  QList<QMetaObject::Connection> connections_;
  qreal width_ = 0;
  qreal min_column_width_ = 140;
  qreal gap_ = 6;
  qreal viewport_y_ = 0;
  qreal viewport_height_ = 0;
  qreal content_height_ = 0;
  int columns_ = 1;
  std::vector<QRectF> rects_;  /**< By the stream's row. */
  std::vector<qreal> bottoms_; /**< Each column's, for the next entry. */
  std::vector<int> visible_;   /**< The stream's rows held, in order. */
};

}  // namespace owl::presentation::ui

#endif  // MASONRYLAYOUT_H
