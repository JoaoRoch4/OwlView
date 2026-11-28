// SPDX-License-Identifier: BSD-3-Clause

#include "drawwindows.h"

#include <QGuiApplication>
#include <QStyleHints>

#include "colors.h"
#include "preferences.h"

namespace {

// With the slider never moved.
constexpr double kDefaultTransparency = 0.2;

QColor rgba(const QColor& color, double alpha) {
  QColor result = color;
  result.setAlphaF(static_cast<float>(alpha));
  return result;
}

// A shadow: black in dark, navy (the light theme's ink) in light, each at
// its own strength (the design's shadow-* tokens).
QColor shadow(double dark_alpha, double light_alpha) {
  return Colors::lightTheme() ? rgba(Colors::of(Colors::Navy), light_alpha)
                              : rgba(Qt::black, dark_alpha);
}

// The light from the top: vulkan-navy over dark, vulkan-mist over light.
QColor topLight(double alpha) {
  return rgba(Colors::lightTheme() ? Colors::of(Colors::VulkanMist)
                                   : Colors::of(Colors::VulkanNavy),
              alpha);
}

// Every menu's glass (DrawMenu, DrawContextMenu): ash-400, corners of 4, a
// shadow close under it.
constexpr qreal kMenuRadius = 4;
constexpr qreal kMenuShadowBlur = 32;
constexpr QPointF kMenuShadowOffset{6, 12};
QColor menuTone() { return Colors::of(Colors::MenuColor); }
QColor menuShadow() { return shadow(0.6, 0.2); }

GlassStep step(qreal position, const QColor& color) {
  GlassStep result;
  result.position = position;
  result.color = color;
  return result;
}

}  // namespace

DrawWindows::DrawWindows(QObject* parent) : Draw(parent) {
  // Every window follows Settings → Appearance as it changes.
  Preferences* prefs = Preferences::instance();
  if (prefs == nullptr) return;
  connect(prefs, &Preferences::glassChanged, this, &Draw::styleChanged);
  connect(prefs, &Preferences::glassBlurChanged, this, &Draw::styleChanged);
  connect(prefs, &Preferences::glassTransparencyChanged, this,
          &Draw::styleChanged);
  // And the theme (Colors), the system's scheme included.
  connect(prefs, &Preferences::themeChanged, this, &Draw::styleChanged);
  if (QGuiApplication::instance() != nullptr) {
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged,
            this, &Draw::styleChanged);
  }
}

DrawWindows::~DrawWindows() = default;

bool DrawWindows::glass() const {
  const Preferences* prefs = Preferences::instance();
  return prefs == nullptr || prefs->glass();
}

bool DrawWindows::blurs() const {
  const Preferences* prefs = Preferences::instance();
  return glass() && (prefs == nullptr || prefs->glassBlur());
}

QColor DrawWindows::tint() const {
  if (!glass()) return opaqueTone();
  const Preferences* prefs = Preferences::instance();
  // The tone's own alpha (clear glass in light) times what the slider
  // leaves.
  QColor color = tone();
  color.setAlphaF(
      color.alphaF() *
      static_cast<float>(1 - (prefs == nullptr ? kDefaultTransparency
                                               : prefs->glassTransparency())));
  return color;
}

QColor DrawWindows::opaqueTone() const {
  // The glass off: the tone without its glass's alpha.
  QColor color = tone();
  color.setAlphaF(1);
  return color;
}

QColor DrawWindows::baseColor() const { return Colors::of(Colors::Ash100); }

QList<GlassStep> DrawWindows::sheen() const {
  // White light from the top-left, gone by 65 % of the diagonal.
  return {step(0, rgba(Qt::white, 0.075)), step(0.22, rgba(Qt::white, 0.03)),
          step(0.45, rgba(Qt::white, 0.008)), step(0.65, rgba(Qt::white, 0))};
}

QColor DrawWindows::edgeColor() const {
  // shadow-glass-edge: faint on dark glass, bright on light.
  return rgba(Qt::white, Colors::lightTheme() ? 0.7 : 0.06);
}

// gradient-edge: indigo to violet, the same in both themes.
QColor DrawWindows::glowStart() const {
  return Colors::of(Colors::VulkanIndigo);
}
QColor DrawWindows::glowEnd() const { return Colors::of(Colors::VulkanViolet); }

QColor DrawDialog::tone() const { return Colors::of(Colors::DialogColor); }
QColor DrawDialog::shadowColor() const { return shadow(0.55, 0.2); }
QColor DrawDialog::lightColor() const { return topLight(0.9); }

qreal DrawMenu::radius() const { return kMenuRadius; }
QColor DrawMenu::tone() const { return menuTone(); }
qreal DrawMenu::shadowBlur() const { return kMenuShadowBlur; }
QPointF DrawMenu::shadowOffset() const { return kMenuShadowOffset; }
QColor DrawMenu::shadowColor() const { return menuShadow(); }

// A context menu is a menu's glass (DrawMenu's), its rows and its deeper
// shadow of its own.
qreal DrawContextMenu::radius() const { return kMenuRadius; }
QColor DrawContextMenu::tone() const { return menuTone(); }
qreal DrawContextMenu::shadowBlur() const { return 24; }
QPointF DrawContextMenu::shadowOffset() const { return {0, 10}; }
QColor DrawContextMenu::shadowColor() const { return shadow(0.9, 0.3); }

QColor DrawPanel::tone() const { return Colors::of(Colors::DrawerColor); }

QColor DrawPanel::opaqueTone() const {
  // The glass off: the drawers' tone without the glass (the ground's white
  // in light), the video faintly behind a portrait drawer, none in
  // landscape, where the drawer fills the screen.
  return rgba(Colors::lightTheme() ? Colors::of(Colors::Ash100)
                                   : Colors::of(Colors::DrawerColor),
              landscape_ ? 1.0 : 0.97);
}

QPointF DrawPanel::shadowOffset() const {
  return {from_left_ ? 10.0 : -10.0, 0};
}

QColor DrawPanel::shadowColor() const { return shadow(0.6, 0.18); }
QColor DrawPanel::lightColor() const { return topLight(0.97); }
QColor DrawPanel::depthColor() const { return Colors::of(Colors::Ash50); }

void DrawPanel::setLandscape(bool landscape) {
  if (landscape_ == landscape) return;
  landscape_ = landscape;
  emit styleChanged();
}

void DrawPanel::setFromLeft(bool from_left) {
  if (from_left_ == from_left) return;
  from_left_ = from_left;
  emit styleChanged();
}

QColor DrawScreen::tone() const { return Colors::of(Colors::DrawerColor); }

QColor DrawScreen::opaqueTone() const {
  // The glass off: the panels' tone, opaque (the ground's white in light).
  return rgba(Colors::lightTheme() ? Colors::of(Colors::Ash100)
                                   : Colors::of(Colors::DrawerColor),
              1.0);
}

QColor DrawScreen::lightColor() const { return topLight(0.97); }

QColor DrawBar::tone() const { return Colors::of(Colors::DrawerColor); }

#include "moc_drawwindows.cpp"  // IWYU pragma: keep
