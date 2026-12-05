// SPDX-License-Identifier: BSD-3-Clause

#ifndef STATICVALUES_H
#define STATICVALUES_H

#include <QtTypes>
#include <array>
#include <cstddef>
#include <numbers>

namespace owl::presentation::style {

/**
 * The app's fixed numbers for light and shade, all constexpr, in one place
 * (the user's request of 2026-11-28: "deixa as variáveis constexpr em uma
 * classe staticvalues"). Render (render.h) does the sums with them; the
 * Draw kinds (drawwindows.h) and the Lamp's (lamp.h) name their depths and
 * shapes here. Changing a value here changes it everywhere it is drawn.
 */
class StaticValues {
 public:
  StaticValues() = delete;

  static constexpr qreal kSqrt2 = std::numbers::sqrt2;
  static constexpr qreal kHalfSqrt2 = std::numbers::sqrt2 / 2;

  /** --- The lamp: at the top right corner, as a corner of any item ------- */
  static constexpr qreal kLampCornerX = 1;
  static constexpr qreal kLampCornerY = 0;

  /**
   * --- A shadow as a real one (Render::cast, Render::contact) -----------
   * The cast shadow: its softness at the ground and per dp up, its
   * darkness at the ground, and the height at which it is half as dark.
   */
  static constexpr qreal kCastBlurBase = 2;
  static constexpr qreal kCastBlurPerDp = 1.6;
  static constexpr qreal kCastAlpha = 0.55;
  static constexpr qreal kCastFalloff = 18;
  /**
   * The contact shade: how far under it lies (a share of the height), its
   * softness, its darkness, and its faster fade.
   */
  static constexpr qreal kContactReach = 0.15;
  static constexpr qreal kContactBlurBase = 1;
  static constexpr qreal kContactBlurPerDp = 0.35;
  static constexpr qreal kContactAlpha = 0.9;
  static constexpr qreal kContactFalloff = 6;
  /** The light theme's share of a shadow's darkness (the ground is white). */
  static constexpr qreal kLightThemeShadow = 0.35;

  /** --- How high each thing stands, in dp (its shadow follows) ----------- */
  static constexpr qreal kDialogDepth = 18;
  static constexpr qreal kMenuDepth = 13;
  static constexpr qreal kContextMenuDepth = 16;
  static constexpr qreal kPanelDepth = 10;
  static constexpr qreal kTileDepth = 5;
  static constexpr qreal kToastDepth = 6;
  static constexpr qreal kControlsDepth = 6;
  static constexpr qreal kBarDepth = 10;
  /** The home rail: folded, and how much higher open. */
  static constexpr qreal kRailDepth = 10;
  static constexpr qreal kRailOpenDepth = 4;

  /**
   * A context menu's shadow: darker than any, grown past it, so it shows on
   * the dark ground (AutorTodo, 2026-11-28: "com sombra e modal").
   */
  static constexpr qreal kContextMenuShadowStrength = 1.6;
  static constexpr qreal kContextMenuShadowSpread = 4;

  /** --- Shapes ------------------------------------------------------------ */
  static constexpr qreal kDialogRadius = 16;
  static constexpr qreal kMenuRadius = 4;

  /**
   * --- Light on a surface -------------------------------------------------
   * A window's light from above: this share of it as a band down the whole
   * top, the rest from the lamp's corner.
   */
  static constexpr qreal kLightBand = 0.6;

  /**
   * --- A surface's depth shade (EasedShade) --------------------------------
   */
  static constexpr std::size_t kShadeStops = 9;
  /** The light theme's share of it. */
  static constexpr qreal kLightThemeShade = 0.25;

  /**
   * --- The ground's light (GroundLight), around the lamp's corner ---------
   */
  static constexpr std::size_t kGroundStops = 4;
  static constexpr std::array<qreal, kGroundStops> kGroundPositions{0, 0.35,
                                                                    0.6, 0.8};
  static constexpr std::array<qreal, kGroundStops> kGroundAlphas{0.05, 0.025,
                                                                 0.008, 0};
  /** Out a little past the farthest corner. */
  static constexpr qreal kGroundReach = 1.1;
};

}  // namespace owl::presentation::style

#endif  // STATICVALUES_H
