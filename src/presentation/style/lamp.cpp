// SPDX-License-Identifier: BSD-3-Clause

#include "lamp.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QStyleHints>
#include <algorithm>

#include "colors.h"
#include "preferences.h"
#include "staticvalues.h"

namespace owl::presentation::style {

Lamp::Lamp(QObject* parent) : Draw(parent) {
  // The shadows' and glows' colours follow the theme, the system's scheme
  // included.
  if (owl::core::Preferences* prefs = owl::core::Preferences::instance()) {
    connect(prefs, &owl::core::Preferences::themeChanged, this,
            &Draw::styleChanged);
  }
  if (qobject_cast<QGuiApplication*>(QCoreApplication::instance()) != nullptr) {
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged,
            this, &Draw::styleChanged);
  }
}

void Light::setSize(QSizeF size) {
  if (size == size_) return;
  size_ = size;
  emit styleChanged();
}

void Light::setReach(qreal reach) {
  if (reach == reach_) return;
  reach_ = reach;
  emit styleChanged();
}

void Light::setColor(const QColor& color) {
  if (color == color_) return;
  color_ = color;
  emit styleChanged();
}

void Glow::setNear(const QColor& near) {
  if (near == near_) return;
  near_ = near;
  emit styleChanged();
}

void Glow::setFar(const QColor& far) {
  if (far == far_) return;
  far_ = far;
  emit styleChanged();
}

void GroundGlow::setSize(QSizeF size) {
  if (size == size_) return;
  size_ = size;
  emit styleChanged();
}

/** On the white ground there is nothing lighter to show. */
bool GroundGlow::shows() const { return !Colors::lightTheme(); }

void Shadow::setHeight(qreal height) {
  if (height == height_) return;
  height_ = height;
  emit styleChanged();
}

void ShadowRail::setOpen(qreal open) {
  if (open == open_) return;
  open_ = open;
  emit styleChanged();
}

qreal ShadowRail::depth() const {
  return StaticValues::kRailDepth +
         StaticValues::kRailOpenDepth * std::clamp(open_, 0.0, 1.0);
}

qreal ShadowRail::fade() const { return std::clamp(open_ + 1, 0.0, 1.0); }

void Shade::setFrom(qreal from) {
  if (from == from_) return;
  from_ = from;
  emit styleChanged();
}

void Shade::setTo(qreal to) {
  if (to == to_) return;
  to_ = to;
  emit styleChanged();
}

}  // namespace owl::presentation::style

#include "moc_lamp.cpp"  // IWYU pragma: keep
