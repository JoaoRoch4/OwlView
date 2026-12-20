// SPDX-License-Identifier: BSD-3-Clause

#include "viewmodes.h"

#include <algorithm>
#include <array>

namespace owl::presentation::ui {

namespace {

struct ModeLook {
  TileLayout::ViewMode mode;
  const char* name; /**< Untranslated: ViewModes::tr() translates it. */
  const char* icon;
};

/** Every view a list can offer, and how the menu shows it. */
constexpr std::array kLooks{
    ModeLook{TileLayout::Masonry,
             QT_TRANSLATE_NOOP("owl::presentation::ui::ViewModes", "Masonry"),
             "icons/masonry.svg"},
    ModeLook{TileLayout::Square,
             QT_TRANSLATE_NOOP("owl::presentation::ui::ViewModes", "Square"),
             "icons/grid-3x3.svg"},
    ModeLook{
        TileLayout::Double,
        QT_TRANSLATE_NOOP("owl::presentation::ui::ViewModes", "Double row"),
        "icons/grid-2x2.svg"},
    ModeLook{TileLayout::List,
             QT_TRANSLATE_NOOP("owl::presentation::ui::ViewModes", "List"),
             "icons/list.svg"},
};

const ModeLook* lookOf(TileLayout::ViewMode mode) {
  const auto* look = std::ranges::find(kLooks, mode, &ModeLook::mode);
  return look == kLooks.end() ? nullptr : look;
}

}  // namespace

QList<ViewOption> ViewModes::options() const {
  QList<ViewOption> options;
  for (const TileLayout::ViewMode mode : offeredModes()) {
    options.append({mode, nameOf(mode), iconOf(mode)});
  }
  return options;
}

void ViewModes::choose(TileLayout::ViewMode mode) {
  if (offeredModes().contains(mode)) applyMode(mode);
}

void ViewModes::chooseColumns(int columns) {
  if (columnChoices().contains(columns)) applyColumns(columns);
}

void ViewModes::next() {
  const QList<TileLayout::ViewMode> modes = offeredModes();
  if (modes.isEmpty()) return;
  // A mode not offered (one of before) moves to the first.
  const qsizetype at = modes.indexOf(mode());
  applyMode(modes[(at + 1) % modes.size()]);
}

QString ViewModes::nameOf(TileLayout::ViewMode mode) {
  const ModeLook* look = lookOf(mode);
  return look ? tr(look->name) : QString();
}

QString ViewModes::iconOf(TileLayout::ViewMode mode) {
  const ModeLook* look = lookOf(mode);
  return look ? QString::fromLatin1(look->icon) : QString();
}

}  // namespace owl::presentation::ui

#include "moc_viewmodes.cpp"  // IWYU pragma: keep
