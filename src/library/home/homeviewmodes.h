// SPDX-License-Identifier: BSD-3-Clause

#ifndef HOMEVIEWMODES_H
#define HOMEVIEWMODES_H

#include <QList>
#include <QPointer>

#include "tilelayout.h"
#include "viewmodes.h"

namespace owl::library::home {

class HomeFeed;

/**
 * The home screen's views: Masonry, with its column count (Auto, 1 to 4),
 * Square, Double row and List, over the HomeFeed's view and columns.
 */
class HomeViewModes final : public owl::presentation::ui::ViewModes {
  Q_OBJECT

 public:
  explicit HomeViewModes(HomeFeed* feed);

  owl::presentation::ui::TileLayout::ViewMode mode() const override;
  QList<int> columnChoices() const override;
  int columns() const override;

 protected:
  QList<owl::presentation::ui::TileLayout::ViewMode> offeredModes()
      const override;
  void applyMode(owl::presentation::ui::TileLayout::ViewMode mode) override;
  void applyColumns(int columns) override;

 private:
  QPointer<HomeFeed> feed_;
};

}  // namespace owl::library::home

#endif  // HOMEVIEWMODES_H
