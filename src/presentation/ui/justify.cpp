// SPDX-License-Identifier: BSD-3-Clause

#include "justify.h"

#include <cmath>
#include <cstddef>
#include <utility>

namespace owl::presentation::ui {

std::vector<JustifiedRow> justify(std::span<const double> aspects, double width,
                                  double row_height, double gap,
                                  int max_per_row) {
  std::vector<JustifiedRow> rows;
  int first = 0;
  int count = 0;
  double sum = 0;  // The row's aspect ratios added up.

  const auto flush = [&](bool last) {
    if (count == 0) return;
    const double gaps = gap * (count - 1);
    double height = (width - gaps) / sum;
    bool fill = true;
    if (last && height > row_height * 1.5) {
      height = row_height;
      fill = false;
    }
    JustifiedRow row;
    row.first = first;
    row.height = static_cast<int>(std::round(height));
    row.filled = fill;
    double used = 0;
    for (int n = 0; n < count; ++n) {
      double tile = std::floor(height * aspects[first + n]);
      if (fill && n == count - 1) tile = std::floor(width - gaps - used);
      used += tile;
      row.widths.push_back(static_cast<int>(tile));
    }
    rows.push_back(std::move(row));
    first += count;
    count = 0;
    sum = 0;
  };

  for (double aspect : aspects) {
    const double with = sum + aspect;
    if (count > 0 && with * row_height + gap * count > width) {
      const double height_with = (width - gap * count) / with;
      const double height_without = (width - gap * (count - 1)) / sum;
      if (std::abs(height_without - row_height) <
          std::abs(height_with - row_height)) {
        flush(false);  // This tile starts the next row.
        count = 1;
        sum = aspect;
        continue;
      }
      ++count;  // This tile closes the row.
      sum = with;
      flush(false);
      continue;
    }
    ++count;
    sum = with;
    if (count == max_per_row) flush(false);
  }
  flush(true);
  return rows;
}

}  // namespace owl::presentation::ui
