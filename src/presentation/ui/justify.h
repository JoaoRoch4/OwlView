// SPDX-License-Identifier: BSD-3-Clause

#ifndef JUSTIFY_H
#define JUSTIFY_H

#include <span>
#include <vector>

namespace owl::presentation::ui {

/**
 * One row of a justified layout: the tiles first .. first + widths.size() - 1
 * of the input, all height high, side by side.
 */
struct JustifiedRow {
  int first = 0;
  int height = 0;
  std::vector<int> widths;
  /** Whether it runs the whole width (the last row may not). */
  bool filled = true;
};

/**
 * Lays tiles of the given aspect ratios (width / height, each > 0) in rows,
 * gallery style: each row is scaled until it fills width exactly, gap between
 * tiles. A row breaks where its height comes out closer to row_height. The
 * widths are floored and the last tile of a filled row takes what is left,
 * so a row adds up to width. The last row is only stretched if that keeps it
 * within 1.5 × row_height; otherwise it stays row_height high and short.
 * The prototype's just() (Claude Design handoff, Player Redesign.dc.html),
 * to the pixel. max_per_row > 0 closes a row at that many tiles however
 * short it is (the drawers show two pictures side by side at most, the
 * user's choice on 2026-10-24); 0 for no limit.
 */
std::vector<JustifiedRow> justify(std::span<const double> aspects, double width,
                                  double row_height, double gap,
                                  int max_per_row = 0);

}  // namespace owl::presentation::ui

#endif  // JUSTIFY_H
