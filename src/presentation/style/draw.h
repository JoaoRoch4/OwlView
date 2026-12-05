// SPDX-License-Identifier: BSD-3-Clause

#ifndef DRAW_H
#define DRAW_H

#include <qqmlregistration.h>

#include <QColor>
#include <QList>
#include <QObject>
#include <QPointF>

#include "render.h"

namespace owl::presentation::style {

/**
 * The root of what the app draws in one style (the user's request of
 * 2026-11-23: "faz cada coisa ter uma classe template virtual até chegar na
 * classe Draw", "as limitações do qml joga pra c++", "define esses valores
 * em cpp e o qml lê"): what a surface looks like, as virtual parameters each
 * kind of surface overrides, down a tree of abstract classes to the kinds
 * QML names (DrawWindows' DrawDialog, DrawMenu, DrawPanel, DrawBar). Every
 * value is here; QML only reads them (GlassSurface, MediaDrawer), so every
 * window follows the same parameters, never its own.
 *
 * The windows themselves stay Qt's types (Popup, Menu, Item), each holding
 * its kind (draw: DrawMenu {}): Qt's Popup can only be subclassed in C++
 * through its private API. Plain virtual classes, not templates: moc can't
 * read a QObject template, and QML can only name a type moc has read.
 */
class Draw : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Draw is abstract: use one of its kinds (DrawDialog…)")
  /** Its corners, in dp (0 square). */
  Q_PROPERTY(qreal radius READ radius NOTIFY styleChanged FINAL)
  /** Its colour, before any glass. */
  Q_PROPERTY(QColor tone READ tone NOTIFY styleChanged FINAL)
  /**
   * How high it stands over what is under it, in dp (0: flat, no shadow).
   * Its shadow follows as a real one does (Render, 2026-11-28): a contact
   * shade close under it and a cast shadow away from the lamp, further,
   * softer and fainter the higher it is.
   */
  Q_PROPERTY(qreal depth READ depth NOTIFY styleChanged FINAL)
  /** Its shadow's layers, for ShadowCast.qml: the contact shade, the cast. */
  Q_PROPERTY(QList<owl::presentation::style::ShadowLayer> shadows READ shadows
                 NOTIFY styleChanged FINAL)
  /**
   * The cast shadow alone: how soft, in dp (0 none), how far, how dark, and
   * how far it grows past the shape before it softens.
   */
  Q_PROPERTY(qreal shadowBlur READ shadowBlur NOTIFY styleChanged FINAL)
  Q_PROPERTY(QPointF shadowOffset READ shadowOffset NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor shadowColor READ shadowColor NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal shadowSpread READ shadowSpread NOTIFY styleChanged FINAL)

 public:
  using QObject::QObject;
  ~Draw() override;

  virtual qreal radius() const = 0;
  virtual QColor tone() const = 0;
  /**
   * Flat unless a kind stands up; its shadow as dark as any unless a kind
   * says (a context menu's darker, to show on the dark ground), grown by
   * nothing unless a kind says.
   */
  virtual qreal depth() const { return 0; }
  virtual qreal shadowStrength() const { return 1; }
  virtual qreal shadowSpread() const { return 0; }

  QList<ShadowLayer> shadows() const {
    return Render::shadowLayers(depth(), shadowStrength(), shadowSpread());
  }
  qreal shadowBlur() const { return cast().blur; }
  QPointF shadowOffset() const { return cast().offset; }
  QColor shadowColor() const {
    return depth() > 0 ? Render::shadowColor(cast().alpha)
                       : QColor(Qt::transparent);
  }

 signals:
  /** Any of its values changed (Settings → Appearance, a drawer turning). */
  void styleChanged();

 private:
  Render::Layer cast() const {
    return Render::cast(depth(), shadowStrength(), shadowSpread());
  }
};

}  // namespace owl::presentation::style

#endif  // DRAW_H
