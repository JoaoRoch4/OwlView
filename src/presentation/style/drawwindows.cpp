// SPDX-License-Identifier: BSD-3-Clause

#include "drawwindows.h"

#include <QGuiApplication>
#include <QJSEngine>
#include <QStyleHints>

#include "colors.h"
#include "preferences.h"

namespace owl::presentation::style {

namespace {

/** With the slider never moved. */
constexpr double kDefaultTransparency = 0.2;

QColor rgba(const QColor& color, double alpha) {
  QColor result = color;
  result.setAlphaF(static_cast<float>(alpha));
  return result;
}

/** The light from the top: vulkan-navy over dark, vulkan-mist over light. */
QColor topLight(double alpha) {
  return rgba(Colors::lightTheme() ? Colors::of(Colors::VulkanMist)
                                   : Colors::of(Colors::VulkanNavy),
              alpha);
}

/** Every menu's glass (DrawMenu, DrawContextMenu): ash-400. */
QColor menuTone() { return Colors::of(Colors::MenuColor); }

GlassStep step(qreal position, const QColor& color) {
  GlassStep result;
  result.position = position;
  result.color = color;
  return result;
}

}  // namespace

DrawWindows::DrawWindows(QObject* parent) : Draw(parent) {
  // Every window follows Settings → Appearance as it changes.
  owl::core::Preferences* prefs = owl::core::Preferences::instance();
  if (prefs == nullptr) return;
  connect(prefs, &owl::core::Preferences::glassChanged, this,
          &Draw::styleChanged);
  connect(prefs, &owl::core::Preferences::glassBlurChanged, this,
          &Draw::styleChanged);
  connect(prefs, &owl::core::Preferences::glassLightChanged, this,
          &Draw::styleChanged);
  connect(prefs, &owl::core::Preferences::glassTransparencyChanged, this,
          &Draw::styleChanged);
  // And the theme (Colors), the system's scheme included.
  connect(prefs, &owl::core::Preferences::themeChanged, this,
          &Draw::styleChanged);
  if (QGuiApplication::instance() != nullptr) {
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged,
            this, &Draw::styleChanged);
  }
}

DrawWindows::~DrawWindows() = default;

bool DrawWindows::glass() const {
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  return prefs == nullptr || prefs->glass();
}

bool DrawWindows::blurs() const {
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  return glass() && (prefs == nullptr || prefs->glassBlur());
}

bool DrawWindows::lit() const {
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  return glass() && (prefs == nullptr || prefs->glassLight());
}

QColor DrawWindows::tint() const {
  if (!glass()) return opaqueTone();
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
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
  // White light from the lamp's corner (Lamp: the top right), gone by
  // 65 % of the diagonal.
  return {step(0, rgba(Qt::white, 0.075)), step(0.22, rgba(Qt::white, 0.03)),
          step(0.45, rgba(Qt::white, 0.008)), step(0.65, rgba(Qt::white, 0))};
}

QColor DrawWindows::edgeColor() const {
  // shadow-glass-edge: faint on dark glass, bright on light.
  return rgba(Qt::white, Colors::lightTheme() ? 0.7 : 0.06);
}

/** gradient-edge: indigo to violet, or Vice City's neon. */
QColor DrawWindows::glowStart() const {
  return Colors::of(Colors::GlowStartColor);
}
QColor DrawWindows::glowMiddle() const {
  return Colors::of(Colors::GlowMiddleColor);
}
QColor DrawWindows::glowEnd() const { return Colors::of(Colors::GlowEndColor); }

QColor DrawDialog::tone() const { return Colors::of(Colors::DialogColor); }
QColor DrawDialog::lightColor() const { return topLight(0.9); }

QColor DrawMenu::tone() const { return menuTone(); }

/**
 * A context menu is a menu's glass (DrawMenu's), its rows and its deeper
 * shadow (StaticValues) of its own.
 */
QColor DrawContextMenu::tone() const { return menuTone(); }

QColor DrawPanel::tone() const { return Colors::of(Colors::DrawerColor); }

QColor DrawPanel::opaqueTone() const {
  // The glass off: the drawers' tone without the glass (the ground's white
  // in light), the video faintly behind a portrait drawer, none in
  // landscape, where the drawer fills the screen.
  return rgba(Colors::lightTheme() ? Colors::of(Colors::Ash100)
                                   : Colors::of(Colors::DrawerColor),
              landscape_ ? 1.0 : 0.97);
}

QColor DrawPanel::lightColor() const { return topLight(0.97); }
QColor DrawPanel::depthColor() const { return Colors::of(Colors::Ash50); }

void DrawPanel::setLandscape(bool landscape) {
  if (landscape_ == landscape) return;
  landscape_ = landscape;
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

QColor DrawControls::tone() const { return Colors::of(Colors::PlayerColor); }

QColor DrawControls::opaqueTone() const {
  // The glass off: the video still faintly behind.
  return rgba(tone(), 0.9);
}

QColor DrawControls::edgeColor() const { return rgba(Qt::white, 0.06); }

QColor DrawControls::lightColor() const {
  return rgba(Colors::of(Colors::VulkanNavy), 0.9);
}

void DrawControls::setFloating(bool floating) {
  if (floating_ == floating) return;
  floating_ = floating;
  emit styleChanged();
}

DrawModal::~DrawModal() {
  // A modal destroyed while open lets go of what is behind.
  if (open_) Modals::instance()->add(-1);
}

void DrawModal::letGo() {
  letting_go_ = true;
  QMetaObject::invokeMethod(
      this,
      [this] {
        // Unless it was opened again meanwhile.
        if (letting_go_) setOpen(false);
      },
      Qt::QueuedConnection);
}

void DrawModal::setOpen(bool open) {
  letting_go_ = false;
  if (open == open_) return;
  open_ = open;
  Modals::instance()->add(open ? 1 : -1);
  emit openChanged();
}

Modals* Modals::instance() {
  static Modals modals;
  return &modals;
}

Modals* Modals::create(QQmlEngine* /*qml*/, QJSEngine* /*js*/) {
  QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
  return instance();
}

void Modals::add(int by) {
  const bool was = open();
  count_ += by;
  if (open() != was) emit openChanged();
}

QColor DrawStats::barColor() const { return rgba(Qt::white, 0.5); }

QColor DrawStats::lateColor() const {
  return Colors::darkOf(Colors::ErrorColor);
}

QColor DrawStats::lineColor() const { return rgba(Qt::white, 0.6); }

}  // namespace owl::presentation::style

#include "moc_drawwindows.cpp"  // IWYU pragma: keep
