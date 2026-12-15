// SPDX-License-Identifier: BSD-3-Clause

#ifndef VIEWMODES_H
#define VIEWMODES_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QString>

#include "tilelayout.h"

namespace owl::presentation::ui {

/** One view a list offers: its mode, its name and Lucide's icon for it. */
struct ViewOption {
  Q_GADGET
  QML_VALUE_TYPE(viewOption)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(owl::presentation::ui::TileLayout::ViewMode mode MEMBER mode FINAL)
  Q_PROPERTY(QString name MEMBER name FINAL)
  Q_PROPERTY(QString icon MEMBER icon FINAL)

 public:
  TileLayout::ViewMode mode = TileLayout::Masonry;
  QString name; /**< Translated. */
  QString icon; /**< Relative to MediaPlayer/: `icons/<name>.svg`. */

  friend bool operator==(const ViewOption&, const ViewOption&) = default;
};

/**
 * The views a list offers, for the one view menu every list shows
 * (ViewMenu.qml; the user, 2026-12-15: "faça uma classe virtual que crie um
 * menu universal de tipos de visualização"). Each list has its own: the
 * drawers' TileViewModes over a TileLayout, the home screen's HomeViewModes
 * over the HomeFeed. This class decides what every list decides alike (the
 * names, the icons, what a tap moves to, that a mode or a column count not
 * offered is ignored); a subclass says what its list offers and where the
 * choice goes, and emits modeChanged and columnsChanged when its list's
 * change.
 */
class ViewModes : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("A list makes its own.")
  /** The views offered, in the menu's order. */
  Q_PROPERTY(QList<owl::presentation::ui::ViewOption> options READ options
                 NOTIFY optionsChanged FINAL)
  Q_PROPERTY(owl::presentation::ui::TileLayout::ViewMode mode READ mode NOTIFY
                 modeChanged FINAL)
  /** Lucide's icon for the mode on show, for the view button. */
  Q_PROPERTY(QString icon READ icon NOTIFY modeChanged FINAL)
  /**
   * The masonry's column counts offered (0 is Auto: as many as the width
   * holds); none when the list has no such choice.
   */
  Q_PROPERTY(QList<int> columnChoices READ columnChoices NOTIFY optionsChanged
                 FINAL)
  /** The column count chosen, one of columnChoices; 0 without a choice. */
  Q_PROPERTY(int columns READ columns NOTIFY columnsChanged FINAL)

 public:
  using QObject::QObject;

  QList<ViewOption> options() const;
  virtual TileLayout::ViewMode mode() const = 0;
  virtual QList<int> columnChoices() const = 0;
  virtual int columns() const = 0;
  QString icon() const { return iconOf(mode()); }

  /** Shows mode, if offered. */
  Q_INVOKABLE void choose(owl::presentation::ui::TileLayout::ViewMode mode);
  /** Shows the masonry in columns, if offered. */
  Q_INVOKABLE void chooseColumns(int columns);
  /** The next view offered after the one on show (a tap on the button). */
  Q_INVOKABLE void next();

  static QString nameOf(TileLayout::ViewMode mode);
  static QString iconOf(TileLayout::ViewMode mode);

 signals:
  void optionsChanged();
  void modeChanged();
  void columnsChanged();

 protected:
  /** The modes this list offers, in the menu's order. */
  virtual QList<TileLayout::ViewMode> offeredModes() const = 0;
  /** Shows mode, one of offeredModes(). */
  virtual void applyMode(TileLayout::ViewMode mode) = 0;
  /** Shows the masonry in columns, one of columnChoices(). */
  virtual void applyColumns(int columns) = 0;
};

}  // namespace owl::presentation::ui

#endif  // VIEWMODES_H
