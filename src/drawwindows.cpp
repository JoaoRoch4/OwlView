// SPDX-License-Identifier: BSD-3-Clause

#include "drawwindows.h"

#include "preferences.h"

namespace {

// The Vulkanic Ashes' tokens.
constexpr QColor kAsh50(0x13, 0x13, 0x13);   // The ground (Config.mainColor).
constexpr QColor kAsh75(0x14, 0x14, 0x14);   // Panels and bars.
constexpr QColor kAsh100(0x1a, 0x1a, 0x1a);  // Dialogs.
constexpr QColor kAsh400(0x31, 0x31, 0x31);  // Menus.
constexpr QColor kDepth(0x0e, 0x0e, 0x0e);   // Below the ground, never black.
constexpr QColor kIndigo(0x38, 0x45, 0x89);  // gradient-edge's ends.
constexpr QColor kViolet(0x5a, 0x44, 0x85);
// vulkan-navy, the light from the top (gradient-panel, gradient-dialog).
constexpr int kNavyR = 29;
constexpr int kNavyG = 45;
constexpr int kNavyB = 70;
// With the slider never moved.
constexpr double kDefaultTransparency = 0.2;

QColor navy(double alpha) {
  return QColor::fromRgbF(kNavyR / 255.0F, kNavyG / 255.0F, kNavyB / 255.0F,
                          static_cast<float>(alpha));
}

QColor black(double alpha) {
  return QColor::fromRgbF(0, 0, 0, static_cast<float>(alpha));
}

QColor white(double alpha) {
  return QColor::fromRgbF(1, 1, 1, static_cast<float>(alpha));
}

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
  QColor color = tone();
  color.setAlphaF(
      static_cast<float>(1 - (prefs == nullptr ? kDefaultTransparency
                                               : prefs->glassTransparency())));
  return color;
}

QColor DrawWindows::baseColor() const { return kAsh50; }

QList<GlassStep> DrawWindows::sheen() const {
  // Gone by 65 % of the diagonal.
  return {step(0, white(0.075)), step(0.22, white(0.03)),
          step(0.45, white(0.008)), step(0.65, white(0))};
}

QColor DrawWindows::edgeColor() const { return white(0.06); }

QColor DrawDialog::tone() const { return kAsh100; }
QColor DrawDialog::shadowColor() const { return black(0.55); }
QColor DrawDialog::lightColor() const { return navy(0.9); }

QColor DrawMenu::tone() const { return kAsh400; }
QColor DrawMenu::shadowColor() const { return black(0.6); }

QColor DrawPanel::tone() const { return kAsh75; }

QColor DrawPanel::opaqueTone() const {
  // The video faintly behind a portrait drawer; none in landscape, where
  // the drawer fills the screen.
  QColor color = kAsh75;
  if (!landscape_) color.setAlphaF(0.97F);
  return color;
}

QPointF DrawPanel::shadowOffset() const {
  return {from_left_ ? 10.0 : -10.0, 0};
}

QColor DrawPanel::shadowColor() const { return black(0.6); }
QColor DrawPanel::lightColor() const { return navy(0.97); }
QColor DrawPanel::depthColor() const { return kDepth; }
QColor DrawPanel::glowStart() const { return kIndigo; }
QColor DrawPanel::glowEnd() const { return kViolet; }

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

QColor DrawBar::tone() const { return kAsh75; }

#include "moc_drawwindows.cpp"  // IWYU pragma: keep
