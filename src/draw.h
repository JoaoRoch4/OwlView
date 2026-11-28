// SPDX-License-Identifier: BSD-3-Clause

#ifndef DRAW_H
#define DRAW_H

#include <qqmlregistration.h>

#include <QColor>
#include <QObject>
#include <QPointF>

// The root of what the app draws in one style (the user's request of
// 2026-11-23: "faz cada coisa ter uma classe template virtual até chegar na
// classe Draw", "as limitações do qml joga pra c++", "define esses valores
// em cpp e o qml lê"): what a surface looks like, as virtual parameters each
// kind of surface overrides, down a tree of abstract classes to the kinds
// QML names (DrawWindows' DrawDialog, DrawMenu, DrawPanel, DrawBar). Every
// value is here; QML only reads them (GlassSurface, MediaDrawer), so every
// window follows the same parameters, never its own.
//
// The windows themselves stay Qt's types (Popup, Menu, Item), each holding
// its kind (draw: DrawMenu {}): Qt's Popup can only be subclassed in C++
// through its private API. Plain virtual classes, not templates: moc can't
// read a QObject template, and QML can only name a type moc has read.
class Draw : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Draw is abstract: use one of its kinds (DrawDialog…)")
  // Its corners, in dp (0 square).
  Q_PROPERTY(qreal radius READ radius NOTIFY styleChanged FINAL)
  // Its colour, before any glass.
  Q_PROPERTY(QColor tone READ tone NOTIFY styleChanged FINAL)
  // Its shadow, falling away from the light: how soft, in dp (0 none), how
  // far, and how dark.
  Q_PROPERTY(qreal shadowBlur READ shadowBlur NOTIFY styleChanged FINAL)
  Q_PROPERTY(QPointF shadowOffset READ shadowOffset NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor shadowColor READ shadowColor NOTIFY styleChanged FINAL)
  // How far the shadow grows past the shape before it softens, in dp.
  Q_PROPERTY(qreal shadowSpread READ shadowSpread NOTIFY styleChanged FINAL)

 public:
  using QObject::QObject;
  ~Draw() override;

  virtual qreal radius() const = 0;
  virtual QColor tone() const = 0;
  // None unless a kind casts one.
  virtual qreal shadowBlur() const { return 0; }
  virtual QPointF shadowOffset() const { return {}; }
  virtual QColor shadowColor() const { return Qt::transparent; }
  virtual qreal shadowSpread() const { return 0; }

 signals:
  // Any of its values changed (Settings → Appearance, a drawer turning).
  void styleChanged();
};

#endif  // DRAW_H
