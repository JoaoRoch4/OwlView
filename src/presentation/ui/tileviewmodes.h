// SPDX-License-Identifier: BSD-3-Clause

#ifndef TILEVIEWMODES_H
#define TILEVIEWMODES_H

#include <QList>
#include <QPointer>

#include "tilelayout.h"
#include "viewmodes.h"

namespace owl::presentation::ui {

/**
 * A drawer's views (the playlist, the file browser): Masonry, Square, Double
 * row and List, over its TileLayout's mode, and the masonry's columns, Auto
 * to 4, as the home screen's (2026-12-16).
 */
class TileViewModes final : public ViewModes {
  Q_OBJECT

 public:
  explicit TileViewModes(TileLayout* layout);

  TileLayout::ViewMode mode() const override;
  QList<int> columnChoices() const override;
  int columns() const override;

 protected:
  QList<TileLayout::ViewMode> offeredModes() const override;
  void applyMode(TileLayout::ViewMode mode) override;
  void applyColumns(int columns) override;

 private:
  QPointer<TileLayout> layout_;
};

}  // namespace owl::presentation::ui

#endif  // TILEVIEWMODES_H
