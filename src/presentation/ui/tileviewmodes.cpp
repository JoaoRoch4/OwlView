// SPDX-License-Identifier: BSD-3-Clause

#include "tileviewmodes.h"

namespace owl::presentation::ui {

TileViewModes::TileViewModes(TileLayout* layout)
    : ViewModes(layout), layout_(layout) {
  connect(layout, &TileLayout::modeChanged, this, &ViewModes::modeChanged);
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
