// SPDX-License-Identifier: BSD-3-Clause

#ifndef MASONRYLAYOUT_H
#define MASONRYLAYOUT_H

#include <owl/hdelegate.h>
#include <qqmlregistration.h>

#include <QAbstractItemModel>
#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QPointer>
#include <QRectF>
#include <QSizeF>
#include <unordered_map>
#include <vector>

namespace owl::presentation::ui {

class MasonryLayout;

/**
 * One tile of a MasonryLayout as a model of one row, for a drawer's
 * delegates (MasonryView in TileView.qml): the list's roles of its item and
 * what a TileView's row gives (tileWidth, tileHeight, sourceRow,
 * showDuration), so the same delegates serve both views.
 */
class MasonryTile : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("A MasonryLayout makes its tiles.")

 public:
  enum Role {
    kTileWidthRole = Qt::UserRole + 3000,
    kTileHeightRole,
    kSourceRowRole,
    kShowDurationRole,
  };

  MasonryTile(MasonryLayout* layout, int source_row);

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  /** Its place or its item changed: the delegate reads them again. */
  void changed(const QList<int>& roles);

 private:
  MasonryLayout* layout_;
  int source_row_;
};

/**
 * The Image Board Helper's masonry (its feed's "Masonry (whole images)",
 * the user's request, 2026-10-25) for any list (since 2026-12-16, the
 * user: "cria uma classe universal para o mosaico e aplica em tudo,
 * inclusive nas playlists e no explorador de arquivos"): columns at least
 * minColumnWidth wide with gap between them, each picture whole at its own
 * shape (the list's role `aspect`), the next one in the shortest column (the
 * IBH's CSS columns run down each column, which a list that grows at its end
 * can't keep without moving what shows). A folder (role `isFolder`, the file
 * browser) is a band across the whole width, moved in by its `depth`, and
 * the files after it start the columns again under it.
 *
 * It lays out every item of the list, but as a model it holds only those
 * near the viewport (viewportY, viewportHeight, a screen either side), so a
 * list of thousands makes a few dozen delegates; each row has the list's
 * roles of its item and its place (tileX, tileY, tileWidth, tileHeight),
 * its row in the list (sourceRow) and whether it is a folder's band
 * (header).
 *
 * The reordering is the masonry's (the user: "implementar o reordenamento
 * na própria classe do mosaico e as gavetas só exibirem"): a list that
 * offers owl::library::Reorderable is reached only through delegates bound
 * to it; while a finger drags (beginDrag, dragTo) the item takes the place
 * of the tile under it and the rest move, and on release (endDrag) the
 * list is asked to move it.
 */
class MasonryLayout : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  /** The list laid out: a HomeStream, or a drawer's list. */
  Q_PROPERTY(QAbstractItemModel* model READ model WRITE setModel NOTIFY
                 modelChanged FINAL)
  Q_PROPERTY(qreal width READ width WRITE setWidth NOTIFY layoutChanged FINAL)
  Q_PROPERTY(qreal minColumnWidth READ minColumnWidth WRITE setMinColumnWidth
                 NOTIFY layoutChanged FINAL)
  Q_PROPERTY(qreal gap READ gap WRITE setGap NOTIFY layoutChanged FINAL)
  /**
   * Exactly this many columns, on any screen (the view menu's count: 1 for
   * One column, 2 for Two columns); 0, as many of minColumnWidth as the
   * width holds (Auto). Every picture is whole in every mode (since
   * 2026-12-15): no crop of a very tall one, and fitHeight keeps it on the
   * screen.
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
  /** A folder's band's height. */
  Q_PROPERTY(qreal headerHeight READ headerHeight WRITE setHeaderHeight NOTIFY
                 layoutChanged FINAL)
  /** How far each folder level moves its band in. */
  Q_PROPERTY(
      qreal indent READ indent WRITE setIndent NOTIFY layoutChanged FINAL)
  Q_PROPERTY(qreal viewportY READ viewportY WRITE setViewportY NOTIFY
                 viewportChanged FINAL)
  Q_PROPERTY(qreal viewportHeight READ viewportHeight WRITE setViewportHeight
                 NOTIFY viewportChanged FINAL)
  /**
   * Off while its drawer is closed: no rows and no layout, so a closed
   * drawer holds no delegates; on again, laid out at once (as TileLayout).
   */
  Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)
  /** The columns' total height, the tallest one's. */
  Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY layoutChanged FINAL)
  Q_PROPERTY(int columns READ columns NOTIFY layoutChanged FINAL)
  /** The list's row being dragged; -1 when none. */
  Q_PROPERTY(int draggedRow READ draggedRow NOTIFY dragChanged FINAL)

 public:
  /** Far above any list's roles: the list's own pass through. */
  enum Role {
    kTileXRole = Qt::UserRole + 2000,
    kTileYRole,
    kTileWidthRole,
    kTileHeightRole,
    kSourceRowRole,
    kHeaderRole,
    kTileRole, /**< A MasonryTile: the drawers' delegates read it. */
  };

  /** A frame narrower than this has no room for its duration chip. */
  static constexpr qreal kDurationMinWidth = 150;

  /** An entry whose shape isn't known yet: a video's usual. */
  static constexpr double kDefaultAspect = 16.0 / 9.0;

  explicit MasonryLayout(QObject* parent = nullptr);

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  QAbstractItemModel* model() const { return model_; }
  void setModel(QAbstractItemModel* model);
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
  qreal headerHeight() const { return header_height_; }
  void setHeaderHeight(qreal height);
  qreal indent() const { return indent_; }
  void setIndent(qreal indent);
  qreal viewportY() const { return viewport_y_; }
  void setViewportY(qreal y);
  qreal viewportHeight() const { return viewport_height_; }
  void setViewportHeight(qreal height);
  bool active() const { return active_; }
  void setActive(bool active);
  qreal contentHeight() const { return content_height_; }
  int columns() const { return columns_; }
  int draggedRow() const { return dragged_; }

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
  static QSizeF tileSize(qreal column_width, double aspect, qreal fit_height);

  /**
   * The start of the post after (direction 1) or before (-1) the edge y,
   * as the Image Board Helper's feed buttons jump (jumpPost): the nearest
   * tile top below y + 1, or above y - 1, so inside a long post the one
   * before is its own start. -1 when there is none.
   */
  Q_INVOKABLE qreal postStart(qreal y, int direction) const;

  /**
   * The list's row of the first item at the edge y: the lowest row whose
   * tile ends below y (one in the gap under y, the next); -1 past the end.
   * Where a drawer stands, by item.
   */
  Q_INVOKABLE int sourceRowAt(qreal y) const;
  /** The top of the list's row source_row's tile; -1 when there is none. */
  Q_INVOKABLE qreal yOf(int source_row) const;

  /** Whether the list can be put in order now (a drag may start). */
  Q_INVOKABLE bool canReorder() const;
  /**
   * Starts dragging the list's row source_row; false, and nothing starts,
   * when the list can't be put in order now or it is a folder.
   */
  Q_INVOKABLE bool beginDrag(int source_row);
  /**
   * The finger at (x, y) of the masonry: the dragged item takes the place
   * of the tile there (or, off every tile, of the nearest one above).
   */
  Q_INVOKABLE void dragTo(qreal x, qreal y);
  /** Let go: the list is asked to move the item where it now is. */
  Q_INVOKABLE void endDrag();
  /** Let go without a move: every item back where it was. */
  Q_INVOKABLE void cancelDrag();

  /** The place of the list's row source_row (MasonryTile's). */
  QRectF rectOf(int source_row) const;

 signals:
  void modelChanged();
  void layoutChanged();
  void viewportChanged();
  void activeChanged();
  void dragChanged();

 private:
  /** A column's width, columns_ of them across width_ with gap_ between. */
  qreal columnWidth() const;
  /** Every entry placed again (another width, shapes learnt, a reset). */
  void relayout();
  /** The entries from position first on placed after those before. */
  void place(int first);
  /** The model's rows: the list's items near the viewport, in order. */
  void updateVisible();
  /** A tile's place changed: the rows showing them, told. */
  void placesChanged();
  /** The list's rows changed in a way that moves every tile. */
  void sourceReshaped();
  /** The list's value of the role called name at row, or fallback. */
  QVariant sourceValue(int row, const QByteArray& name,
                       const QVariant& fallback) const;
  double aspectAt(int row) const;
  bool folderAt(int row) const;
  int depthAt(int row) const;
  /** The order the items are placed in: the list's, but for a drag. */
  void resetOrder();
  /** Ends a drag; moves the list when move is set. */
  void finishDrag(bool move);

  QPointer<QAbstractItemModel> model_;
  QList<QMetaObject::Connection> connections_;
  QHash<QByteArray, int> source_roles_;  /**< The list's, by name. */
  /** The list's Reorderable, reached only through these. */
  owl::HDelegate<bool()> can_reorder_;
  owl::HDelegate<void(int, int)> move_;
  qreal width_ = 0;
  qreal min_column_width_ = 140;
  qreal gap_ = 6;
  int fixed_columns_ = 0;
  qreal fit_height_ = 0;
  qreal header_height_ = 48;
  qreal indent_ = 0;
  qreal viewport_y_ = 0;
  qreal viewport_height_ = 0;
  bool active_ = true;
  qreal content_height_ = 0;
  int columns_ = 1;
  int dragged_ = -1;          /**< The list's row dragged, or -1. */
  std::vector<int> order_;    /**< The list's rows by place. */
  std::vector<QRectF> rects_; /**< By the list's row. */
  std::vector<qreal> bottoms_; /**< Each column's, for the next entry. */
  std::vector<int> visible_;  /**< The list's rows held, in order. */
  /** The tiles made for the rows held, by the list's row. */
  mutable std::unordered_map<int, MasonryTile*> tiles_;
  /** Each tile told it changed. */
  void tilesChanged(const QList<int>& roles);
};

}  // namespace owl::presentation::ui

#endif  // MASONRYLAYOUT_H
