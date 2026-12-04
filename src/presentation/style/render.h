// SPDX-License-Identifier: BSD-3-Clause

#ifndef RENDER_H
#define RENDER_H

#include <qqmlregistration.h>

#include <QColor>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QSizeF>
#include <algorithm>
#include <array>
#include <cstddef>

#include "staticvalues.h"

namespace owl::presentation::style {

/**
 * One stop of a gradient the app draws (the glass's sheen, a shade, the
 * ground's light): where, and what colour.
 */
struct GlassStep {
  Q_GADGET
  QML_VALUE_TYPE(glassStep)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(qreal position MEMBER position FINAL)
  Q_PROPERTY(QColor color MEMBER color FINAL)

 public:
  qreal position = 0;
  QColor color;

  friend bool operator==(const GlassStep&, const GlassStep&) = default;
};

/**
 * One layer of a shadow, as a RectangularShadow draws it (ShadowCast.qml):
 * how far it falls, how soft, how far it grows first, and its colour.
 */
struct ShadowLayer {
  Q_GADGET
  QML_VALUE_TYPE(shadowLayer)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QPointF offset MEMBER offset FINAL)
  Q_PROPERTY(qreal blur MEMBER blur FINAL)
  Q_PROPERTY(qreal spread MEMBER spread FINAL)
  Q_PROPERTY(QColor color MEMBER color FINAL)

 public:
  QPointF offset;
  qreal blur = 0;
  qreal spread = 0;
  QColor color;

  friend bool operator==(const ShadowLayer&, const ShadowLayer&) = default;
};

/**
 * Every sum of light and shade the app draws (the user's requests of
 * 2026-11-28: "deixe todo o cálculo de luz e sombra em c++ e com constexpr
 * se possível", "a sombra não é só uma cor mas range dinâmico, igual uma
 * sombra real", "pra isso crie uma classe render"): QML only draws what
 * comes out. The Lamp (lamp.h) and the windows (drawwindows.h) ask it.
 *
 * The lamp: at the top right corner of the screen, high up, its light
 * travelling down and to the left at 45°.
 *
 * A shadow as a real one: what casts it stands depth dp above what it falls
 * on. Two layers. The contact shade (ambient occlusion) hugs the thing,
 * dark and sharp, and fades fast as it rises. The cast shadow falls away
 * from the lamp as far as the thing is high, softer the higher (the lamp
 * isn't a point: the penumbra widens with the height) and lighter (the
 * same light spread wider). So a shadow runs from dark at the edge to
 * nothing, and a thing up high casts a far, soft, faint one.
 *
 * Everything that doesn't need a QColor is constexpr, and checked by
 * static_asserts in render.cpp.
 */
class Render {
 public:
  Render() = delete;

  // --- The lamp ---------------------------------------------------------

  /** Where it is, as a corner of any item: (1, 0), the top right. */
  static constexpr QPointF corner() {
    return {StaticValues::kLampCornerX, StaticValues::kLampCornerY};
  }
  /**
   * Which way its light travels, a unit vector: from its corner toward the
   * middle, at 45° (down and to the left).
   */
  static constexpr QPointF direction() {
    return {corner().x() > 0.5 ? -StaticValues::kHalfSqrt2
                               : StaticValues::kHalfSqrt2,
            corner().y() > 0.5 ? -StaticValues::kHalfSqrt2
                               : StaticValues::kHalfSqrt2};
  }
  static constexpr bool fromRight() { return corner().x() > 0.5; }
  /** The corner of an item of size the lamp lights. */
  static constexpr QPointF litCorner(QSizeF size) {
    return {corner().x() * size.width(), corner().y() * size.height()};
  }
  /** The point distance px along the lamp's way from from. */
  static constexpr QPointF along(QPointF from, qreal distance) {
    return from + direction() * distance;
  }

  // --- Shadows ----------------------------------------------------------

  /** A layer before its colour: the theme gives the colour (shadowLayers). */
  struct Layer {
    QPointF offset;
    qreal blur = 0;
    qreal spread = 0;
    qreal alpha = 0;
  };

  /** Where a shadow falls: away from the lamp, as far as the thing is high. */
  static constexpr QPointF offsetFor(qreal depth) {
    return direction() * depth;
  }
  /**
   * The cast shadow of a thing depth dp up: away from the lamp, softer and
   * lighter the higher; strength scales its darkness, spread grows it
   * before it softens. None without depth.
   */
  static constexpr Layer cast(qreal depth, qreal strength = 1,
                              qreal spread = 0) {
    if (depth <= 0) return {};
    return {offsetFor(depth),
            StaticValues::kCastBlurBase + StaticValues::kCastBlurPerDp * depth,
            spread,
            std::min(1.0, strength * StaticValues::kCastAlpha *
                              StaticValues::kCastFalloff /
                              (StaticValues::kCastFalloff + depth))};
  }
  /**
   * Its contact shade: close under it, dark and sharp, gone fast as it
   * rises.
   */
  static constexpr Layer contact(qreal depth, qreal strength = 1) {
    if (depth <= 0) return {};
    return {offsetFor(depth * StaticValues::kContactReach),
            StaticValues::kContactBlurBase +
                StaticValues::kContactBlurPerDp * depth,
            0,
            std::min(1.0, strength * StaticValues::kContactAlpha *
                              StaticValues::kContactFalloff /
                              (StaticValues::kContactFalloff + depth))};
  }
  /** Both, the contact shade first (drawn under the cast one). */
  static constexpr std::array<Layer, 2> layers(qreal depth, qreal strength = 1,
                                               qreal spread = 0) {
    return {contact(depth, strength), cast(depth, strength, spread)};
  }
  /**
   * As ShadowCast draws them, in the theme's shadow colour: black over dark,
   * the navy ink over light (fainter there, the ground being white).
   */
  static QList<ShadowLayer> shadowLayers(qreal depth, qreal strength = 1,
                                         qreal spread = 0);
  /** The theme's shadow colour at alpha, the light theme's share of it. */
  static QColor shadowColor(qreal alpha);
  // The light theme's share of a shadow's darkness.

  // --- Light on a surface -----------------------------------------------

  /**
   * A window's light from above: band of it falls as a band down the whole
   * top, the rest from the lamp's corner (the top lit all along, most
   * toward the lamp).
   */
  static constexpr qreal band() { return StaticValues::kLightBand; }
  /**
   * Where the band is gone, as a gradient's position over a surface height
   * px tall: reach px down.
   */
  static constexpr qreal bandEnd(qreal reach, qreal height) {
    return std::min(1.0, reach / std::max(1.0, height));
  }
  /** The glass's sheen reaches along the shorter side's diagonal. */
  static constexpr qreal sheenReach(QSizeF size) {
    return StaticValues::kSqrt2 * std::min(size.width(), size.height());
  }
  /** color at share of its alpha. */
  static QColor share(const QColor& color, qreal share);

  // --- Shade and glow ---------------------------------------------------

  /**
   * A surface's depth shade (EasedShade): from `from` opacity on the
   * lamp's side to `to` on the other, eased (t²), in StaticValues::kShadeStops
   * stops at even positions from the left.
   */
  static constexpr std::array<qreal, StaticValues::kShadeStops> shadeAlphas(
      qreal from, qreal to) {
    std::array<qreal, StaticValues::kShadeStops> alphas{};
    for (std::size_t i = 0; i < StaticValues::kShadeStops; ++i) {
      const qreal t = static_cast<qreal>(i) / (StaticValues::kShadeStops - 1);
      const qreal u = fromRight() ? 1 - t : t;
      alphas[i] = from + (to - from) * u * u;
    }
    return alphas;
  }
  static QList<GlassStep> shadeStops(qreal from, qreal to);

  /**
   * The ground's light (GroundLight): the ink, faint, around the lamp's
   * corner of the screen, out a little past the farthest corner; on the
   * dark ground only.
   */
  static constexpr qreal groundRadius(QSizeF size) {
    return StaticValues::kGroundReach * hypot(size.width(), size.height());
  }
  static QList<GlassStep> groundStops();

  /**
   * An edge's glow (gradient-edge) from near, on the lamp's side, to far:
   * its left and right ends.
   */
  static QColor glowLeft(const QColor& near, const QColor& far) {
    return fromRight() ? far : near;
  }
  static QColor glowRight(const QColor& near, const QColor& far) {
    return fromRight() ? near : far;
  }

 private:
  /** std::hypot is constexpr only from C++26. */
  static constexpr qreal hypot(qreal x, qreal y) {
    const qreal square = x * x + y * y;
    if (square <= 0) return 0;
    qreal root = square > 1 ? square : 1;
    for (int i = 0; i < 64; ++i) root = (root + square / root) / 2;
    return root;
  }
};

}  // namespace owl::presentation::style

#endif  // RENDER_H
