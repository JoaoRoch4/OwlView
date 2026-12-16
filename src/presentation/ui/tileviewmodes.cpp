// SPDX-License-Identifier: BSD-3-Clause

#include "tileviewmodes.h"

namespace owl::presentation::ui {

TileViewModes::TileViewModes(TileLayout* layout)
    : ViewModes(layout), layout_(layout) {
  connect(layout, &TileLayout::modeChanged, this, &ViewModes::modeChanged);
  connect(layout, &TileLayout::columnsChanged, this,
          &ViewModes::columnsChanged);
}

QList<int> TileViewModes::columnChoices() const { return {0, 1, 2, 3, 4}; }

int TileViewModes::columns() const { return layout_ ? layout_->columns() : 0; }

void TileViewModes::applyColumns(int columns) {
  if (layout_) layout_->setColumns(columns);
}

TileLayout::ViewMode TileViewModes::mode() const {
  return layout_ ? layout_->mode() : TileLayout::Masonry;
}

QList<TileLayout::ViewMode> TileViewModes::offeredModes() const {
  return {TileLayout::Masonry, TileLayout::Square, TileLayout::Double,
          TileLayout::List};
}

void TileViewModes::applyMode(TileLayout::ViewMode mode) {
  if (layout_) layout_->setMode(mode);
}

}  // namespace owl::presentation::ui

#include "moc_tileviewmodes.cpp"  // IWYU pragma: keep
