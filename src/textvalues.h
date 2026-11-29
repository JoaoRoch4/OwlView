// SPDX-License-Identifier: BSD-3-Clause

#ifndef TEXTVALUES_H
#define TEXTVALUES_H

#include <QFont>
#include <QtTypes>
#include <array>
#include <cstddef>

#include "appbase.h"
#include "colors.h"
#include "staticvalues.h"

// One kind of DrawText's style (TextValues' tables). Everything but the
// size has a default: a style says only where it differs from the body's.
struct TextStyle {
  // Its size in px (every style says it: TextValues' k…Size).
  int size = 0;
  QFont::Weight weight = QFont::Normal;
  bool italic = false;
  bool underline = false;
  bool strikeout = false;
  QFont::Capitalization caps = QFont::MixedCase;
  // Between letters, in px (QFont::AbsoluteSpacing, as QML's).
  qreal letterSpacing = 0;
  bool monospace = false;
  // Drawn as its TrueType curves on the GPU (Text.CurveRendering: sharp at
  // any size or zoom, no glyph in pixels; the user's choice of 2026-11-29),
  // or, false, as a distance field (Text.QtRendering, Qt's default): a kind
  // whose small letters look worse as curves turns it off here.
  bool vector = true;
  // Its lines' height, as a share of the font's (Text.lineHeight).
  qreal lineHeight = 1;
  // The letters' colour, and whether it lies over a picture (the dark
  // half in both themes).
  Colors::Color color = Colors::SecondaryColor;
  bool overPicture = false;
  // How much the letters let through (their colour's alpha, 0 opaque),
  // and the whole text's opacity (Item.opacity: its shadow and mark too).
  qreal transparency = 0;
  qreal opacity = 1;
  // How high it stands, in dp (Draw::depth: 0 flat, no shadow), and how
  // dark its shadow is (Draw::shadowStrength).
  qreal depth = 0;
  qreal shadowStrength = 1;
  // A link's colour inside it (Text.linkColor: DrawText::inLink).
  Colors::Color link = Colors::VulkanMist;
  // The mark behind it ("marcado", a highlighter's): whether, its colour,
  // and how much the mark lets through.
  bool marked = false;
  Colors::Color mark = Colors::VulkanViolet;
  qreal markTransparency = 0;
};

// A table of TextValues: every kind's style (each a DrawText kind of
// drawtext.h).
struct TextTheme {
  TextStyle display;
  TextStyle title;
  TextStyle name;
  TextStyle body;
  TextStyle secondary;
  TextStyle label;
  TextStyle caption;
  TextStyle badge;
  TextStyle link;
  TextStyle marked;
  TextStyle mono;
};

// Every text style of the app, all constexpr, in one place (the user's
// requests of 2026-11-29: "crie uma classe text filha de draw contendo
// vários métodos de formatação", "no qml só passa a variável que vem de uma
// classe de armazenamento de texto constexpr", "cria uma versão claro"):
// what each kind of DrawText (drawtext.h) looks like, as a dark table and
// its light version. The theme picks the table as it changes, and every
// text drawn from it is drawn again ("ou só redesenha o text"): no restart.
//
// A colour can't be constexpr (QColor isn't), so a style names a role of
// the palette (Colors::Color) and the table's theme gives its half: the
// dark table the dark half, the light one the light half. A text over a
// picture (overPicture) takes the dark half in both, as the overlay does.
class TextValues : public AppBase {
 public:
  TextValues() = delete;

  // --- Sizes, in px (QML's font.pixelSize: dp, with the scale) ----------
  // The sizes the QML wrote by hand until 2026-11-29, each of one kind.
  static constexpr int kDisplaySize = 22;    // The Home's title, a badge.
  static constexpr int kTitleSize = 18;      // A dialog's or popup's title.
  static constexpr int kNameSize = 16;       // A row's name (a folder).
  static constexpr int kBodySize = 15;       // Text, a choice, a button.
  static constexpr int kSecondarySize = 14;  // A second line, a toast.
  static constexpr int kLabelSize = 13;      // A section's label, a tab.
  static constexpr int kCaptionSize = 12;    // A count, a detail.
  static constexpr int kBadgeSize = 11;      // Over a picture: its format.

  // A label's letters spaced apart, in px (TextTabs' 0.78).
  static constexpr qreal kLabelSpacing = 0.78;
  // How high a text over a picture stands, in dp: its shadow (Draw's).
  static constexpr qreal kBadgeDepth = 2;
  // The mark behind a marked text: its room around the letters and its
  // corners, in dp.
  static constexpr qreal kMarkPadding = 2;
  static constexpr qreal kMarkRadius = 3;
  // The dark table's mark: the violet, this much see-through.
  static constexpr qreal kDarkMarkTransparency = 0.45;

  // A kind's style and a table of them (their definitions are above the
  // class: a struct's member defaults aren't read until the class around it
  // ends, too late for the tables below).
  using Style = TextStyle;
  using Theme = TextTheme;

  // Every style of a table, to go over all of them.
  static constexpr std::size_t kStyles = 11;
  static constexpr std::array<Style Theme::*, kStyles> kAll{
      &Theme::display,   &Theme::title,  &Theme::name,    &Theme::body,
      &Theme::secondary, &Theme::label,  &Theme::caption, &Theme::badge,
      &Theme::link,      &Theme::marked, &Theme::mono};

  // --- The dark table ------------------------------------------------------
  // On the dark ground (#121212): the white ink, grey for what is second,
  // the mist for links (the palette's one blue light enough to read on
  // it), a violet mark.
  static constexpr Theme kDark{
      .display = {.size = kDisplaySize, .weight = QFont::Bold},
      .title = {.size = kTitleSize, .weight = QFont::Medium},
      .name = {.size = kNameSize},
      .body = {.size = kBodySize},
      .secondary = {.size = kSecondarySize,
                    .color = Colors::SecondaryTextColor},
      .label = {.size = kLabelSize,
                .weight = QFont::Medium,
                .caps = QFont::AllUppercase,
                .letterSpacing = kLabelSpacing,
                .color = Colors::SecondaryTextColor},
      .caption = {.size = kCaptionSize, .color = Colors::SecondaryTextColor},
      .badge = {.size = kBadgeSize, .overPicture = true, .depth = kBadgeDepth},
      .link = {.size = kBodySize,
               .underline = true,
               .color = Colors::VulkanMist},
      .marked = {.size = kBodySize,
                 .marked = true,
                 .markTransparency = kDarkMarkTransparency},
      .mono = {.size = kLabelSize, .monospace = true},
  };

  // --- The light version ---------------------------------------------------
  // The dark table with what the white ground needs changed: links in the
  // indigo (the mist would vanish on white), the mark the mist, opaque,
  // under the navy ink, and the badge's shadow as dark as in dark (the
  // light theme's shadows are this much fainter: Render::shadowColor).
  // (A lambda: a member function isn't defined until the class ends.)
  static constexpr Theme kLight = [] {
    Theme theme = kDark;
    for (Style Theme::* style : kAll)
      (theme.*style).link = Colors::VulkanIndigo;
    theme.link.color = Colors::VulkanIndigo;
    theme.marked.mark = Colors::VulkanMist;
    theme.marked.markTransparency = 0;
    theme.badge.shadowStrength = 1 / StaticValues::kLightThemeShadow;
    return theme;
  }();

  // The table of a theme.
  static constexpr const Theme& of(bool light) {
    return light ? kLight : kDark;
  }
};

#endif  // TEXTVALUES_H
