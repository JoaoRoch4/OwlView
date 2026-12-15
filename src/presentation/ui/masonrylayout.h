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
#include <QSizeF>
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
  /**
   * Exactly this many columns, on any screen (HomeFeed::masonryColumns: 1
   * for One column, 2 for Two columns); 0, as many of minColumnWidth as
   * the width holds (Masonry). Every picture is whole in every mode (since
   * 2026-12-15, Masonry too): no crop of a very tall one, and fitHeight
   * keeps it on the screen.
   */
  Q_PROPERTY(int fixedColumns READ fixedColumns WRITE setFixedColumns NOTIFY
                 layoutChanged FINAL)
  /**
   * The tallest a tile gets, in every mode: the height the list shows
   * (the view's, less what floats over its top), so each picture is seen
   * whole (the user's request, 2026-12-05: in one column "ela não está
   * aparecendo inteira"). A taller one is narrowed to its shape and
   * centred in its column. 0: no limit.
   */
  Q_PROPERTY(qreal fitHeight READ fitHeight WRITE setFitHeight NOTIFY
                 layoutChanged FINAL)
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
  int fixedColumns() const { return fixed_columns_; }
  void setFixedColumns(int count);
  qreal fitHeight() const { return fit_height_; }
  void setFitHeight(qreal height);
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

  /**
   * A tile's size in a column column_width wide, for a picture of aspect
   * (width / height): the column's width at the picture's shape, never
   * cropped (a comic too, in every mode since 2026-12-15), and no taller
   * than fit_height when it is above 0 (narrower then).
   */
  static QSizeF tileSize(qreal column_width, double aspect,
                         qreal fit_height);

  /**
   * The start of the post after (direction 1) or before (-1) the edge y,
   * as the Image Board Helper's feed buttons jump (jumpPost): the nearest
   * tile top below y + 1, or above y - 1, so inside a long post the one
   * before is its own start. -1 when there is none.
   */
  Q_INVOKABLE qreal postStart(qreal y, int direction) const;

 signals:
  void streamChanged();
  void layoutChanged();
  void viewportChanged();

 private:
  /** A column's width, columns_ of them across width_ with gap_ between. */
  qreal columnWidth() const;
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
  int fixed_columns_ = 0;
  qreal fit_height_ = 0;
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
