// SPDX-License-Identifier: BSD-3-Clause

#include "homeviewmodes.h"

#include "homefeed.h"

namespace owl::library::home {

using owl::presentation::ui::TileLayout;

HomeViewModes::HomeViewModes(HomeFeed* feed)
    : owl::presentation::ui::ViewModes(feed), feed_(feed) {
  connect(feed, &HomeFeed::viewChanged, this, &ViewModes::modeChanged);
  connect(feed, &HomeFeed::columnsChanged, this, &ViewModes::columnsChanged);
}

TileLayout::ViewMode HomeViewModes::mode() const {
  return feed_ ? feed_->view() : TileLayout::Masonry;
}

QList<int> HomeViewModes::columnChoices() const { return {0, 1, 2, 3, 4}; }

int HomeViewModes::columns() const { return feed_ ? feed_->columns() : 0; }

QList<TileLayout::ViewMode> HomeViewModes::offeredModes() const {
  return {TileLayout::Masonry, TileLayout::Square, TileLayout::Double,
          TileLayout::List};
}

void HomeViewModes::applyMode(TileLayout::ViewMode mode) {
  if (feed_) feed_->setView(mode);
}

void HomeViewModes::applyColumns(int columns) {
  if (feed_) feed_->setColumns(columns);
}

}  // namespace owl::library::home

#include "moc_homeviewmodes.cpp"  // IWYU pragma: keep
