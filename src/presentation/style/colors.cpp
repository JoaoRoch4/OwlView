// SPDX-License-Identifier: BSD-3-Clause

#include "colors.h"

#include <QGuiApplication>
#include <QLatin1StringView>
#include <QString>
#include <QStyleHints>
#include <algorithm>
#include <array>
#include <span>

#include "preferences.h"

namespace owl::presentation::style {

namespace {

using Pair = Colors::Pair;

/** The glass's own alpha, out of 255 (0.85). */
constexpr int kGlassAlpha = 217;

/** The same in both themes. */
constexpr Pair both(const QColor& color) { return {color, color}; }

/**
 * The palette, one Pair per Color (the Vulkanic Ashes tokens' values; an
 * alpha out of 255).
 */
constexpr std::array<Pair, Colors::kCount> palette() {
  std::array<Pair, Colors::kCount> p{};
  p[Colors::Ash50] = {QColor(0x0e, 0x0e, 0x0e), QColor(0xfa, 0xfa, 0xfb)};
  p[Colors::Ash100] = {QColor(0x13, 0x13, 0x13), QColor(0xff, 0xff, 0xff)};
  p[Colors::Ash200] = {QColor(0x1a, 0x1a, 0x1a), QColor(0xf5, 0xf5, 0xf7)};
  p[Colors::Ash300] = {QColor(0x25, 0x25, 0x25), QColor(0xe9, 0xe9, 0xec)};
  p[Colors::Ash400] = {QColor(0x31, 0x31, 0x31), QColor(0xff, 0xff, 0xff)};
  p[Colors::Ash500] = {QColor(0x3e, 0x3e, 0x3e), QColor(0xd4, 0xd4, 0xd8)};
  p[Colors::Ash600] = {QColor(0x4a, 0x4a, 0x4a), QColor(0xb4, 0xb4, 0xb9)};
  p[Colors::Ash800] = {QColor(0x88, 0x88, 0x88), QColor(0x6e, 0x6e, 0x73)};
  p[Colors::Ash900] = {QColor(0xb3, 0xb3, 0xb3), QColor(0x55, 0x55, 0x5b)};
  p[Colors::VulkanNavy] = both(QColor(0x1d, 0x2d, 0x46));
  p[Colors::VulkanDeep] = both(QColor(0x2d, 0x3b, 0x6a));
  p[Colors::VulkanIndigo] = both(QColor(0x38, 0x45, 0x89));
  p[Colors::VulkanBlue] = both(QColor(0x44, 0x57, 0x85));
  p[Colors::VulkanPlum] = both(QColor(0x47, 0x36, 0x6d));
  p[Colors::VulkanViolet] = both(QColor(0x5a, 0x44, 0x85));
  p[Colors::VulkanMist] = both(QColor(0xdd, 0xe2, 0xf4));
  p[Colors::Navy] = both(QColor(0x09, 0x10, 0x2b));
  // The glass: white and the drawers' 20, 20, 20, each at 0.85; the
  // slider's transparency on top (0.68 at its 20 %).
  p[Colors::ClearGlass] = both(QColor(255, 255, 255, kGlassAlpha));
  p[Colors::DarkGlass] = both(QColor(20, 20, 20, kGlassAlpha));
  p[Colors::MainColor] = p[Colors::Ash100];
  p[Colors::SecondaryColor] = {QColor(0xff, 0xff, 0xff), p[Colors::Navy].dark};
  p[Colors::SecondaryTextColor] = {QColor(0x9a, 0x9a, 0x9a),
                                   QColor(0x5c, 0x5f, 0x6b)};
  p[Colors::DimTextColor] = {QColor(0xbb, 0xbb, 0xbb),
                             QColor(0x3e, 0x42, 0x50)};
  p[Colors::HighlightColor] = p[Colors::Ash800];
  p[Colors::ActiveColor] = {p[Colors::VulkanDeep].dark,
                            p[Colors::VulkanMist].dark};
  p[Colors::BadgeColor] = p[Colors::VulkanViolet];
  // The windows: dark glass (a menu and a dialog keep their ash tones,
  // as glass), clear glass in light.
  p[Colors::DrawerColor] = {p[Colors::DarkGlass].dark,
                            p[Colors::ClearGlass].light};
  p[Colors::MenuColor] = {QColor(0x31, 0x31, 0x31, kGlassAlpha),
                          p[Colors::ClearGlass].light};
  p[Colors::DialogColor] = {QColor(0x1a, 0x1a, 0x1a, kGlassAlpha),
                            p[Colors::ClearGlass].light};
  p[Colors::FrameColor] = p[Colors::Ash300];
  p[Colors::FieldColor] = {QColor(255, 255, 255, 23), QColor(9, 16, 43, 15)};
  p[Colors::CurrentLineColor] = {QColor(255, 255, 255, 20),
                                 QColor(9, 16, 43, 20)};
  p[Colors::PressedColor] = {QColor(255, 255, 255, 31), QColor(9, 16, 43, 31)};
  p[Colors::ErrorColor] = {QColor(0xff, 0x8a, 0x80), QColor(0xc6, 0x28, 0x28)};
  // Amber (Material's amber A100 on dark, a deep amber on light).
  p[Colors::WarningColor] = {QColor(0xff, 0xd1, 0x80),
                             QColor(0xb2, 0x6a, 0x00)};
  p[Colors::DialogScrimColor] = {QColor(2, 2, 2, 184), QColor(2, 2, 2, 122)};
  p[Colors::OverlayColor] = both(QColor(2, 2, 2, 209));
  p[Colors::PlayerColor] = both(p[Colors::Ash100].dark);
  p[Colors::PlayedStartColor] = both(QColor(0x21, 0xa1, 0xde));
  p[Colors::PlayedMiddleColor] = both(QColor(0x4e, 0x6e, 0xb5));
  p[Colors::PlayedEndColor] = both(QColor(0x7a, 0x3a, 0x8c));
  p[Colors::GlowStartColor] = p[Colors::VulkanIndigo];
  p[Colors::GlowMiddleColor] = both(QColor(0x49, 0x45, 0x87));
  p[Colors::GlowEndColor] = p[Colors::VulkanViolet];
  // The blue and the purple the SVGs are drawn in.
  p[Colors::IconEdgeColor] = both(QColor(0x21, 0xa1, 0xde));
  p[Colors::IconFillColor] = both(QColor(0x5b, 0x20, 0x67));
  p[Colors::VideoColor] = both(QColor(0, 0, 0));
  return p;
}

constexpr std::array<Pair, Colors::kCount> kPalette = palette();

/** A colour a theme has its own value for; the rest is dark's. */
struct OwnColor {
  Colors::Color color;
  QColor value;
};

/** Vice City's neon, blue through purple to hot pink. */
constexpr QColor kNeonBlue(0x21, 0xa1, 0xde);
constexpr QColor kNeonPurple(0xa0, 0x4f, 0xe0);
constexpr QColor kNeonPink(0xff, 0x4f, 0xb8);
constexpr auto kNeon = std::to_array<OwnColor>({
    {Colors::PlayedStartColor, kNeonBlue},
    {Colors::PlayedMiddleColor, kNeonPurple},
    {Colors::PlayedEndColor, kNeonPink},
    {Colors::GlowStartColor, kNeonBlue},
    {Colors::GlowMiddleColor, kNeonPurple},
    {Colors::GlowEndColor, kNeonPink},
});

constexpr QColor grey(int level) { return {level, level, level}; }

/** Monochrome's: each coloured one as a grey near its lightness. */
constexpr auto kGreys = std::to_array<OwnColor>({
    {Colors::VulkanNavy, grey(0x2c)},
    {Colors::VulkanDeep, grey(0x46)},
    {Colors::VulkanIndigo, grey(0x55)},
    {Colors::VulkanBlue, grey(0x5e)},
    {Colors::VulkanPlum, grey(0x4a)},
    {Colors::VulkanViolet, grey(0x64)},
    {Colors::VulkanMist, grey(0xe4)},
    {Colors::ActiveColor, grey(0x46)},
    {Colors::BadgeColor, grey(0x64)},
    {Colors::PlayedStartColor, grey(0x80)},
    {Colors::PlayedMiddleColor, grey(0xb4)},
    {Colors::PlayedEndColor, grey(0xe8)},
    {Colors::GlowStartColor, grey(0x55)},
    {Colors::GlowMiddleColor, grey(0x80)},
    {Colors::GlowEndColor, grey(0xaa)},
    {Colors::IconEdgeColor, grey(0xc0)},
    {Colors::IconFillColor, grey(0x7a)},
});

/** The own colours of the theme in use: none for most. */
std::span<const OwnColor> ownColors() {
  if (Colors::neon()) return kNeon;
  if (Colors::monochrome()) return kGreys;
  return {};
}

}  // namespace

Colors::Colors(QObject* parent) : QObject(parent) {
  // Settings → Appearance → Theme, and the system's scheme for "as the
  // system".
  if (owl::core::Preferences* prefs = owl::core::Preferences::instance();
      prefs != nullptr) {
    connect(prefs, &owl::core::Preferences::themeChanged, this,
            &Colors::changed);
  }
  if (QGuiApplication::instance() != nullptr) {
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged,
            this, &Colors::changed);
  }
}

Colors::~Colors() = default;

bool Colors::lightTheme() {
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  if (prefs == nullptr) return false;
  switch (prefs->theme()) {
    case owl::core::Preferences::Light:
      return true;
    case owl::core::Preferences::System:
      return QGuiApplication::instance() != nullptr &&
             QGuiApplication::styleHints()->colorScheme() ==
                 Qt::ColorScheme::Light;
    case owl::core::Preferences::Dark:
    case owl::core::Preferences::ViceCity:
    case owl::core::Preferences::Monochrome:
      break;
  }
  return false;
}

bool Colors::neon() {
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  return prefs != nullptr && prefs->theme() == owl::core::Preferences::ViceCity;
}

bool Colors::monochrome() {
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  return prefs != nullptr &&
         prefs->theme() == owl::core::Preferences::Monochrome;
}

const Colors::Pair& Colors::pair(Color color) { return kPalette.at(color); }

QColor Colors::darkOf(Color color) {
  const std::span<const OwnColor> own = ownColors();
  const auto found = std::ranges::find(own, color, &OwnColor::color);
  return found != own.end() ? found->value : pair(color).dark;
}

QColor Colors::of(Color color) {
  return lightTheme() ? pair(color).light : darkOf(color);
}

QColor Colors::tagColor(const QString& ns) const {
  /** A namespace and its chip's tone. */
  struct NamespaceTone {
    QLatin1StringView ns;
    Color tone;
  };
  // The namespaces SearchQuery reads; the Vulkan tones are fills, never
  // text, and the same in both themes.
  static constexpr auto kNamespaceTones = std::to_array<NamespaceTone>({
      {QLatin1StringView("creator"), VulkanViolet},
      {QLatin1StringView("series"), VulkanIndigo},
      {QLatin1StringView("character"), VulkanBlue},
      {QLatin1StringView("meta"), VulkanDeep},
      {QLatin1StringView("rating"), VulkanPlum},
  });
  const auto* found = std::ranges::find_if(
      kNamespaceTones,
      [&ns](const NamespaceTone& tone) { return tone.ns == ns; });
  return of(found != kNamespaceTones.end() ? found->tone : BadgeColor);
}

}  // namespace owl::presentation::style

#include "moc_colors.cpp"  // IWYU pragma: keep
