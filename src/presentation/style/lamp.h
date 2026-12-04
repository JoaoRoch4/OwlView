// SPDX-License-Identifier: BSD-3-Clause

#ifndef LAMP_H
#define LAMP_H

#include <qqmlregistration.h>

#include <QColor>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QSizeF>

#include "draw.h"
#include "render.h"
#include "staticvalues.h"

namespace owl::presentation::style {

/**
 * The app's one light (the user's requests of 2026-11-28: "faz a fonte de
 * luz ser universal no app ela vem do canto superior direito e o brilho e
 * sombra universal respeitando", "faz a classe lamp filhas light, glow e
 * shadow", "faz lamp filha de draw"): at the top right corner, its light
 * travelling down and to the left at 45°. Every light, glow and shadow the
 * app draws asks it, so they all agree. Lamp says where it is; its kinds
 * say what an item needs: Light (the light falling on a surface), Glow
 * (what shines on the lamp's side) and Shadow (what falls away from it).
 * Every sum is Render's, every fixed number StaticValues': QML only sets
 * what it shows (a size, how open) and draws what comes out. A kind of Draw,
 * as everything the app draws: no shape (radius 0), the light's white as
 * its tone. Its values follow the theme (styleChanged).
 */
class Lamp : public owl::presentation::style::Draw {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Lamp is abstract: use Light, Glow or Shadow")
  /** Where it is, as a corner of any item: (1, 0), the top right. */
  Q_PROPERTY(QPointF corner READ corner CONSTANT FINAL)
  /** Which way its light travels, a unit vector: down and to the left. */
  Q_PROPERTY(QPointF direction READ direction CONSTANT FINAL)
  /** It is on the right: the right side is the lit one, the left the dark. */
  Q_PROPERTY(bool fromRight READ fromRight CONSTANT FINAL)

 public:
  explicit Lamp(QObject* parent = nullptr);

  qreal radius() const override { return 0; }
  QColor tone() const override { return Qt::white; }

  static constexpr QPointF corner() { return Render::corner(); }
  static constexpr QPointF direction() { return Render::direction(); }
  static constexpr bool fromRight() { return Render::fromRight(); }
  static constexpr QPointF litCorner(QSizeF size) {
    return Render::litCorner(size);
  }
};

/**
 * The light on a surface (a window's light from above): from the lamp's
 * corner of the surface, gone reach px along the lamp's way (start to end,
 * cornerColor to clear), with band of it also falling as a band down the
 * whole top (bandColor to clear at bandEnd), so the top is lit end to end
 * and most toward the lamp.
 */
class Light : public owl::presentation::style::Lamp {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QSizeF size READ size WRITE setSize NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal reach READ reach WRITE setReach NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal band READ band CONSTANT FINAL)
  Q_PROPERTY(QPointF start READ start NOTIFY styleChanged FINAL)
  Q_PROPERTY(QPointF end READ end NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal bandEnd READ bandEnd NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor bandColor READ bandColor NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor cornerColor READ cornerColor NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor clearColor READ clearColor NOTIFY styleChanged FINAL)

 public:
  using Lamp::Lamp;

  QSizeF size() const { return size_; }
  void setSize(QSizeF size);
  virtual qreal reach() const { return reach_; }
  void setReach(qreal reach);
  QColor color() const { return color_; }
  void setColor(const QColor& color);
  static constexpr qreal band() { return Render::band(); }
  QPointF start() const { return Render::litCorner(size_); }
  QPointF end() const { return Render::along(start(), reach()); }
  qreal bandEnd() const { return Render::bandEnd(reach(), size_.height()); }
  QColor bandColor() const { return Render::share(color_, band()); }
  QColor cornerColor() const { return Render::share(color_, 1 - band()); }
  QColor clearColor() const { return Render::share(color_, 0); }

 private:
  QSizeF size_{0, 0};
  qreal reach_ = 0;
  QColor color_{Qt::transparent};
};

/**
 * The glass's sheen (GlassSurface): from the lamp's corner along the
 * shorter side's diagonal; its stops are the window's (DrawWindows::sheen).
 */
class Sheen : public owl::presentation::style::Light {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Light::Light;
  qreal reach() const override { return Render::sheenReach(size()); }
};

/**
 * What shines on the lamp's side: a window's lit edges (the top, and the
 * side toward the lamp: rightEdge), and an edge's glow (gradient-edge) from
 * near, on the lamp's side, to far (leftColor, rightColor).
 */
class Glow : public owl::presentation::style::Lamp {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(bool rightEdge READ rightEdge CONSTANT FINAL)
  Q_PROPERTY(QColor near READ near WRITE setNear NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor far READ far WRITE setFar NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor leftColor READ leftColor NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor rightColor READ rightColor NOTIFY styleChanged FINAL)

 public:
  using Lamp::Lamp;

  static constexpr bool rightEdge() { return Render::fromRight(); }
  QColor near() const { return near_; }
  void setNear(const QColor& near);
  QColor far() const { return far_; }
  void setFar(const QColor& far);
  QColor leftColor() const { return Render::glowLeft(near_, far_); }
  QColor rightColor() const { return Render::glowRight(near_, far_); }

 private:
  QColor near_;
  QColor far_;
};

/**
 * The ground's light (GroundLight): the ink, faint, around the lamp's
 * corner of the screen (a RadialGradient from center out to glowRadius,
 * with stops), on the dark ground only (shows).
 */
class GroundGlow : public owl::presentation::style::Glow {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QSizeF size READ size WRITE setSize NOTIFY styleChanged FINAL)
  Q_PROPERTY(QPointF center READ center NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal glowRadius READ glowRadius NOTIFY styleChanged FINAL)
  Q_PROPERTY(QList<owl::presentation::style::GlassStep> stops READ stops NOTIFY
                 styleChanged FINAL)
  Q_PROPERTY(bool shows READ shows NOTIFY styleChanged FINAL)

 public:
  using Glow::Glow;

  QSizeF size() const { return size_; }
  void setSize(QSizeF size);
  QPointF center() const { return Render::litCorner(size_); }
  qreal glowRadius() const { return Render::groundRadius(size_); }
  QList<GlassStep> stops() const { return Render::groundStops(); }
  bool shows() const;

 private:
  QSizeF size_{0, 0};
};

/**
 * A shadow cast away from the lamp by a thing depth dp up (ShadowCast.qml
 * draws Draw::shadows): further, softer and fainter the higher. A plain
 * Shadow takes its height from QML; its kinds name theirs (StaticValues).
 */
class Shadow : public owl::presentation::style::Lamp {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(qreal height READ height WRITE setHeight NOTIFY styleChanged FINAL)

 public:
  using Lamp::Lamp;

  /** How high the thing is: Draw::depth, unless a kind names its own. */
  qreal height() const { return height_; }
  void setHeight(qreal height);
  qreal depth() const override { return height_; }
  static constexpr QPointF offsetFor(qreal depth) {
    return Render::offsetFor(depth);
  }

 private:
  qreal height_ = 0;
};

/** A home tile's, lifted off the ground (shadow-tile). */
class ShadowTile : public owl::presentation::style::Shadow {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Shadow::Shadow;
  qreal depth() const override { return StaticValues::kTileDepth; }
};

/** A toast's, over everything. */
class ShadowToast : public owl::presentation::style::Shadow {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Shadow::Shadow;
  qreal depth() const override { return StaticValues::kToastDepth; }
};

/** The player's floating controls', over the video. */
class ShadowControls : public owl::presentation::style::Shadow {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Shadow::Shadow;
  qreal depth() const override { return StaticValues::kControlsDepth; }
};

/** A bar's over the list under it (BarShadow). */
class ShadowBar : public owl::presentation::style::Shadow {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Shadow::Shadow;
  qreal depth() const override { return StaticValues::kBarDepth; }
};

/**
 * The home rail's, higher as it opens (open: 0 folded, 1 open; a rail
 * sliding away, below 0, fades it: fade).
 */
class ShadowRail : public owl::presentation::style::Shadow {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(qreal open READ open WRITE setOpen NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal fade READ fade NOTIFY styleChanged FINAL)

 public:
  using Shadow::Shadow;
  qreal open() const { return open_; }
  void setOpen(qreal open);
  qreal depth() const override;
  qreal fade() const;

 private:
  qreal open_ = 0;
};

/**
 * A surface's depth shade (EasedShade): from `from` opacity on the lamp's
 * side to `to` on the other, eased (stops).
 */
class Shade : public owl::presentation::style::Shadow {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(qreal from READ from WRITE setFrom NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal to READ to WRITE setTo NOTIFY styleChanged FINAL)
  Q_PROPERTY(QList<owl::presentation::style::GlassStep> stops READ stops NOTIFY
                 styleChanged FINAL)

 public:
  using Shadow::Shadow;
  qreal from() const { return from_; }
  void setFrom(qreal from);
  qreal to() const { return to_; }
  void setTo(qreal to);
  QList<GlassStep> stops() const { return Render::shadeStops(from_, to_); }

 private:
  qreal from_ = 0;
  qreal to_ = 0.45;
};

}  // namespace owl::presentation::style

#endif  // LAMP_H
