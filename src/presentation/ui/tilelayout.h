// SPDX-License-Identifier: BSD-3-Clause

#ifndef TILELAYOUT_H
#define TILELAYOUT_H

#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QModelIndex>
#include <QPointer>
#include <QSettings>
#include <QString>
#include <QTimer>
#include <QVariant>
#include <vector>

namespace owl::presentation::ui {

class TileRow;
class ViewModes;

/**
 * A drawer's items (the playlist, the file browser, the downloads) as frames
 * at their natural shape, laid out in rows for a ListView: one row per
 * ListView delegate, so only the rows on screen exist. Each row's tiles are a
 * small model of their own (TileRow): the source model's roles for those
 * items plus their size, so a delegate binds to them like any model's, and a
 * thumbnail arriving only updates that tile.
 *
 * The view mode picks the layout (three since 2026-10-24, the user's choice:
 * two pictures side by side at most). Masonry: one frame per row across the
 * width (feed, portrait), or justified rows of rowHeight, two frames at most
 * (landscape). Square (2026-12-15): rows of equal squares, as many as fit at
 * 110 or more, the pictures cropped. Double: justified rows of rowHeight ×
 * 0.62, two frames each. List: one line per item. The source's "aspect" role
 * (width / height) gives each frame its shape. A source with "isFolder" and
 * "depth" roles (the file browser) has its folders as header rows, indented by
 * depth × indent (and List's lines too); each run of files at one depth is laid
 * out across the whole width (since 2026-11-16, the user's request: in an open
 * folder the frames shrank by the indent).
 *
 * After a change only the rows it touches are replaced: the layout is greedy
 * from the start, so the rows before never change, and when no item moved
 * (a thumbnail came, its shape with it) the rows alike at the end stay too.
 * So the list keeps its place and the frames on screen don't blink.
 */
class TileLayout : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QAbstractItemModel* model READ model WRITE setModel NOTIFY
                 modelChanged FINAL)
  Q_PROPERTY(qreal width READ width WRITE setWidth NOTIFY layoutChanged FINAL)
  /** Justified rows' height in Masonry; Double scales it. */
  Q_PROPERTY(qreal rowHeight READ rowHeight WRITE setRowHeight NOTIFY
                 layoutChanged FINAL)
  Q_PROPERTY(qreal gap READ gap WRITE setGap NOTIFY layoutChanged FINAL)
  /** Masonry shows one frame per row across the width (portrait). */
  Q_PROPERTY(bool feed READ feed WRITE setFeed NOTIFY layoutChanged FINAL)
  /** A feed frame's tallest height. */
  Q_PROPERTY(qreal feedMaxHeight READ feedMaxHeight WRITE setFeedMaxHeight
                 NOTIFY layoutChanged FINAL)
  /** How far each folder level moves its files in (the file browser). */
  Q_PROPERTY(
      qreal indent READ indent WRITE setIndent NOTIFY layoutChanged FINAL)
  Q_PROPERTY(ViewMode mode READ mode WRITE setMode NOTIFY modeChanged FINAL)
  /**
   * The masonry's column count (MasonryLayout::fixedColumns; 0, Auto: as
   * many as fit), kept with the mode as `views/<key>Columns` (2026-12-16:
   * the drawers show the Home's masonry).
   */
  Q_PROPERTY(
      int columns READ columns WRITE setColumns NOTIFY columnsChanged FINAL)
  /** The views it offers, for the view menu (ViewMenu.qml). */
  Q_PROPERTY(owl::presentation::ui::ViewModes* views READ views CONSTANT FINAL)
  Q_MOC_INCLUDE("viewmodes.h")
  /**
   * Off while its drawer is closed (2026-10-18): no rows at all, so the
   * closed drawers hold no delegates and no pictures, and a rotation or full
   * screen (a new width) relays nothing out; on again, laid out at once.
   */
  Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)
  /**
   * Where the mode is kept for the next run; none when empty. The QSettings
   * key is `views/<key>`.
   */
  Q_PROPERTY(QString settingsKey READ settingsKey WRITE setSettingsKey NOTIFY
                 modeChanged FINAL)

 public:
  /**
   * Not kMasonry: QML only reaches enum values that start with a capital.
   * The values are what QSettings keeps: until 2026-10-24 they were Large 0,
   * Medium 1, Small 2 and List 3, so 2 is left out and read as Double.
   * Single (2026-10-25): the home screen's one column of whole pictures;
   * Two (2026-12-05): its two columns of them, offered only upright. Since
   * 2026-12-15 both are the masonry's column choice and only read from what
   * was kept: setMode() takes them for Double. Square (2026-12-15): rows of
   * equal cropped squares.
   */
  enum ViewMode {
    Masonry = 0,
    Double = 1,
    List = 3,
    Single = 4,
    Two = 5,
    Square = 6
  };
  Q_ENUM(ViewMode)
  /** A row of frames, one item's line (List), or a folder's header. */
  enum RowKind { Tiles, Line, Header };
  Q_ENUM(RowKind)
  enum Role {
    kKindRole = Qt::UserRole + 1,
    kRowHeightRole, /**< Tiles rows; the others are sized by the view. */
    kIndentRole,
    kFirstRole, /**< The source row of its first item. */
    kTilesRole, /**< A TileRow: the row's items. */
  };

  explicit TileLayout(QObject* parent = nullptr);
  ~TileLayout() override;

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  QAbstractItemModel* model() const { return model_; }
  void setModel(QAbstractItemModel* model);
  qreal width() const { return width_; }
  void setWidth(qreal width);
  qreal rowHeight() const { return row_height_; }
  void setRowHeight(qreal height);
  qreal gap() const { return gap_; }
  void setGap(qreal gap);
  bool feed() const { return feed_; }
  void setFeed(bool feed);
  qreal feedMaxHeight() const { return feed_max_height_; }
  void setFeedMaxHeight(qreal height);
  qreal indent() const { return indent_; }
  void setIndent(qreal indent);
  int columns() const { return columns_; }
  void setColumns(int columns);
  ViewMode mode() const { return mode_; }
  void setMode(ViewMode mode);
  QString settingsKey() const { return settings_key_; }
  void setSettingsKey(const QString& key);
  bool active() const { return active_; }
  void setActive(bool active);
  ViewModes* views() const;

  /**
   * Masonry, Square, Double, List, then Masonry again (a tap on a drawer's
   * view button; holding it offers the four).
   */
  Q_INVOKABLE void nextMode();
  /** The row holding the source's item at source_row (to scroll to it); -1. */
  Q_INVOKABLE int rowOf(int source_row) const;
  /**
   * The source row of the first item in row (what the list shows at its
   * top); -1 for no such row.
   */
  Q_INVOKABLE int firstOf(int row) const;

  /** A row as laid out: the source items first .. first + widths.size() - 1. */
  struct Spec {
    RowKind kind = Tiles;
    int first = 0;
    int height = 0;
    int indent = 0;
    std::vector<int> widths;
    bool feed = false; /**< One frame across the width (its duration shows). */
    bool operator==(const Spec&) const = default;
  };

 signals:
  void modelChanged();
  void layoutChanged();
  void modeChanged();
  void columnsChanged();
  void activeChanged();
  /** The rows were laid out again. */
  void laidOut();

 private:
  void scheduleLayout();
  /**
   * The source's items from row on moved or changed: the rows holding them
   * are made again at once, even if their sizes come out the same.
   */
  void sourceMoved(int row);
  void relayout();
  std::vector<Spec> specs() const;
  /** The source's value of role name at row, or fallback without that role. */
  QVariant sourceValue(int row, const QByteArray& name,
                       const QVariant& fallback) const;
  void sourceDataChanged(const QModelIndex& top_left,
                         const QModelIndex& bottom_right,
                         const QList<int>& roles);
  void clearRows();

  QPointer<QAbstractItemModel> model_;
  QList<QMetaObject::Connection> connections_;
  QHash<QByteArray, int> source_roles_; /**< The source's roles, by name. */
  std::vector<Spec> specs_;
  QList<TileRow*> rows_;
  qreal width_ = 0;
  qreal row_height_ = 200;
  qreal gap_ = 4;
  bool feed_ = true;
  qreal feed_max_height_ = 375;
  qreal indent_ = 20;
  ViewMode mode_ = Masonry;
  int columns_ = 0;
  bool active_ = true;
  QString settings_key_;
  QSettings settings_;         /**< Read only: SettingsWriter writes. */
  ViewModes* views_ = nullptr; /**< A TileViewModes, its child. */
  QTimer layout_timer_;        /**< Many changes at once lay out once. */
  /** The first source row whose item moved since the last layout. */
  int dirty_from_ = 0;
};

/**
 * One row of a TileLayout, as a model of its items: the source's roles for
 * them, plus tileWidth, tileHeight (0 in a line or a header), sourceRow and
 * showDuration (wide enough for the duration chip). Forwards the source's
 * changes to those items. Named in QML (not made there) so the rows'
 * delegates can type it.
 */
class TileRow : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("A TileLayout makes its rows.")

 public:
  enum Role {
    kTileWidthRole = Qt::UserRole + 1000,
    kTileHeightRole,
    kSourceRowRole,
    kShowDurationRole,
  };

  TileRow(QAbstractItemModel* source, TileLayout::Spec spec, QObject* parent);

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  int first() const { return spec_.first; }
  int count() const { return static_cast<int>(spec_.widths.size()); }
  /** The source rows first .. last changed: the tiles among them say so. */
  void sourceChanged(int first, int last, const QList<int>& roles);

 private:
  QPointer<QAbstractItemModel> source_;
  TileLayout::Spec spec_;
};

}  // namespace owl::presentation::ui

#endif  // TILELAYOUT_H
