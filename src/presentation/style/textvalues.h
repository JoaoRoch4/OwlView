// SPDX-License-Identifier: BSD-3-Clause

#ifndef TEXTVALUES_H
#define TEXTVALUES_H

#include <QFont>
#include <QtTypes>
#include <array>
#include <cstddef>

#include "colors.h"
#include "staticvalues.h"

namespace owl::presentation::style {

/**
 * One kind of DrawText's style (TextValues' tables). Everything but the
 * size has a default: a style says only where it differs from the body's.
 */
struct TextStyle {
  /** Its size in px (every style says it: TextValues' k…Size). */
  int size = 0;
  QFont::Weight weight = QFont::Normal;
  bool italic = false;
  bool underline = false;
  bool strikeout = false;
  QFont::Capitalization caps = QFont::MixedCase;
  /** Between letters, in px (QFont::AbsoluteSpacing, as QML's). */
  qreal letterSpacing = 0;
  bool monospace = false;
  /**
   * Its digits all as wide (the font's tabular figures, "tnum"): a time
   * in a list doesn't shift as it counts.
   */
  bool tabular = false;
  /**
   * Drawn as its TrueType curves on the GPU (Text.CurveRendering: sharp at
   * any size or zoom, no glyph in pixels; the user's choice of 2026-11-29),
   * or, false, as a distance field (Text.QtRendering, Qt's default): a kind
   * whose small letters look worse as curves turns it off here.
   */
  bool vector = true;
  /** Its lines' height, as a share of the font's (Text.lineHeight). */
  qreal lineHeight = 1;
  /**
   * The letters' colour, and whether it lies over a picture (the dark
   * half in both themes).
   */
  Colors::Color color = Colors::SecondaryColor;
  bool overPicture = false;
  /**
   * How much the letters let through (their colour's alpha, 0 opaque),
   * and the whole text's opacity (Item.opacity: its shadow and mark too).
   */
  qreal transparency = 0;
  qreal opacity = 1;
  /**
   * How high it stands, in dp (Draw::depth: 0 flat, no shadow), and how
   * dark its shadow is (Draw::shadowStrength).
   */
  qreal depth = 0;
  qreal shadowStrength = 1;
  /** A link's colour inside it (Text.linkColor: DrawText::inLink). */
  Colors::Color link = Colors::VulkanMist;
  /**
   * The mark behind it ("marcado", a highlighter's): whether, its colour,
   * and how much the mark lets through.
   */
  bool marked = false;
  Colors::Color mark = Colors::VulkanViolet;
  qreal markTransparency = 0;
};

/**
 * A table of TextValues: every kind's style (each a DrawText kind of
 * drawtext.h, its class named as the field: body is BodyText).
 */
struct TextTheme {
  TextStyle display; /**< 22 medium: the Home's title */
  TextStyle prompt;  /**< 24: the empty player's "Click here" */
  TextStyle title;   /**< 18: a dialog's, popup's or window's title */
  TextStyle heading; /**< 18 bold: a panel's title (Info, Playlists, Rename) */
  TextStyle name;    /**< 16: a row's name (a folder, a playlist), a field */
  TextStyle strongName; /**< 16 bold: a playlist's name over its list */
  TextStyle body;       /**< 15: a setting, a choice, a value, a field */
  TextStyle hint;       /**< 15 grey: what is empty, an explanation */
  TextStyle subhead;    /**< 15 bold, the highlight: a block's title in Info */
  TextStyle button;     /**< 15 medium: a dialog's button */
  TextStyle small;      /**< 14: a line's name, a choice, a button's text */
  TextStyle secondary;  /**< 14 grey: a second line, "Copied" */
  TextStyle action;     /**< 14 medium: a small button ("Copy all") */
  TextStyle detail;     /**< 13 grey: the line under a name (a count) */
  TextStyle chip;       /**< 13 medium: a chip, a place, the rail's names */
  TextStyle tab;        /**< 13 medium, UPPERCASE: a playlist's tab */
  TextStyle label; /**< 13 medium, UPPERCASE, spaced, grey: a section, a tab */
  TextStyle mono;  /**< 13 monospace: a token */
  TextStyle caption;  /**< 12 grey: a detail, a subtitle, a count */
  TextStyle figure;   /**< 12 grey, tabular digits: a duration in a list */
  TextStyle newBadge; /**< 10 bold, spaced, the ground's colour: NEW */
  TextStyle link;     /**< 15, a link's colour, underlined */
  TextStyle marked;   /**< 15, with a mark behind ("marcado") */
  TextStyle badge;    /**< 11 over a picture, with a shadow */
  TextStyle
      picture; /**< 15 over a picture or the video: a tile's name, the speed */
  TextStyle smallPicture; /**< 13 over a picture: a small tile's name */
  TextStyle toast;        /**< 14 over the toast's dark pill */
  TextStyle clock; /**< 14 bold over the video: the times, the seek bubble */
  TextStyle smallClock; /**< 13 bold over the video: the compact bar's times */
  TextStyle tag;        /**< 12 medium over a picture: a tile's chip */
  TextStyle
      pictureCaption; /**< 12 dim over a picture: a download tile's detail */
  TextStyle duration; /**< 11 over a picture: a thumbnail's duration or time */
  TextStyle coverCount; /**< 16 bold over a playlist's cover: its count */
  TextStyle gesture; /**< 22 bold over the video: a gesture's value, restart */
  TextStyle count;   /**< 9 bold on the badge's violet: a tab's count */
  TextStyle smallCount; /**< 8 bold on the badge's violet: the rail's count */
};

/**
 * Every text style of the app, all constexpr, in one place (the user's
 * requests of 2026-11-29: "crie uma classe text filha de draw contendo
 * vários métodos de formatação", "no qml só passa a variável que vem de uma
 * classe de armazenamento de texto constexpr", "cria uma versão claro"):
 * what each kind of DrawText (drawtext.h) looks like, as a dark table and
 * its light version. The theme picks the table as it changes, and every
 * text drawn from it is drawn again ("ou só redesenha o text"): no restart.
 *
 * A colour can't be constexpr (QColor isn't), so a style names a role of
 * the palette (Colors::Color) and the table's theme gives its half: the
 * dark table the dark half, the light one the light half. A text over a
 * picture (overPicture) takes the dark half in both, as the overlay does.
 */
class TextValues {
 public:
  TextValues() = delete;

  /**
   * --- Sizes, in px (QML's font.pixelSize: dp, with the scale) ----------
   * The sizes the QML wrote by hand until 2026-11-29.
   */
  static constexpr int kPromptSize = 24;  /**< The empty player's prompt. */
  static constexpr int kDisplaySize = 22; /**< The Home's title, gestures. */
  static constexpr int kTitleSize = 18;   /**< A dialog's or panel's title. */
  static constexpr int kNameSize = 16;    /**< A row's name (a folder). */
  static constexpr int kBodySize = 15;    /**< Text, a choice, a value. */
  static constexpr int kSecondarySize =
      14;                                 /**< A line's name, a second line. */
  static constexpr int kLabelSize = 13;   /**< A section's label, a tab. */
  static constexpr int kCaptionSize = 12; /**< A count, a detail. */
  static constexpr int kBadgeSize = 11;   /**< Over a picture: its time. */
  static constexpr int kNewSize = 10;     /**< NEW. */
  static constexpr int kCountSize = 9;    /**< A tab's count. */
  static constexpr int kSmallCountSize = 8; /**< The rail's count. */

  /** A label's letters spaced apart, in px (TextTabs' 0.78), and NEW's. */
  static constexpr qreal kLabelSpacing = 0.78;
  static constexpr qreal kNewSpacing = 0.4;
  /** How high a badge over a picture stands, in dp: its shadow (Draw's). */
  static constexpr qreal kBadgeDepth = 2;
  /**
   * The mark behind a marked text: its room around the letters and its
   * corners, in dp.
   */
  static constexpr qreal kMarkPadding = 2;
  static constexpr qreal kMarkRadius = 3;
  /** The dark table's mark: the violet, this much see-through. */
  static constexpr qreal kDarkMarkTransparency = 0.45;

  /**
   * A kind's style and a table of them (their definitions are above the
   * class: a struct's member defaults aren't read until the class around it
   * ends, too late for the tables below).
   */
  using Style = TextStyle;
  using Theme = TextTheme;

  /** Every style of a table, to go over all of them. */
  static constexpr std::size_t kStyles = 36;
  static constexpr std::array<Style Theme::*, kStyles> kAll{
      &Theme::display,        &Theme::prompt,
      &Theme::title,          &Theme::heading,
      &Theme::name,           &Theme::strongName,
      &Theme::body,           &Theme::hint,
      &Theme::subhead,        &Theme::button,
      &Theme::small,          &Theme::secondary,
      &Theme::action,         &Theme::detail,
      &Theme::chip,           &Theme::tab,
      &Theme::label,          &Theme::mono,
      &Theme::caption,        &Theme::figure,
      &Theme::newBadge,       &Theme::link,
      &Theme::marked,         &Theme::badge,
      &Theme::picture,        &Theme::smallPicture,
      &Theme::toast,          &Theme::clock,
      &Theme::smallClock,     &Theme::tag,
      &Theme::pictureCaption, &Theme::duration,
      &Theme::coverCount,     &Theme::gesture,
      &Theme::count,          &Theme::smallCount};

  /**
   * --- The dark table ------------------------------------------------------
   * On the dark ground: the white ink, grey for what is second, the mist
   * for links (the palette's one blue light enough to read on it), a violet
   * mark. The ground is `#121212`. Each style is what the QML wrote by hand for
   * its texts until 2026-11-29 (the migration kept every text as it was): only
   * what it says differs from a plain text (DrawText::font() sets nothing
   * else, so a text inside a button keeps the button's weight, as before).
   * Over a picture (overPicture) the dark half in both themes: white.
   */
  static constexpr Theme kDark{
      // The theme's texts, largest first.
      .display = {.size = kDisplaySize, .weight = QFont::Medium},
      .prompt = {.size = kPromptSize},
      .title = {.size = kTitleSize},
      .heading = {.size = kTitleSize, .weight = QFont::Bold},
      .name = {.size = kNameSize},
      .strongName = {.size = kNameSize, .weight = QFont::Bold},
      .body = {.size = kBodySize},
      .hint = {.size = kBodySize, .color = Colors::SecondaryTextColor},
      .subhead = {.size = kBodySize,
                  .weight = QFont::Bold,
                  .color = Colors::HighlightColor},
      .button = {.size = kBodySize, .weight = QFont::Medium},
      .small = {.size = kSecondarySize},
      .secondary = {.size = kSecondarySize,
                    .color = Colors::SecondaryTextColor},
      .action = {.size = kSecondarySize, .weight = QFont::Medium},
      .detail = {.size = kLabelSize, .color = Colors::SecondaryTextColor},
      .chip = {.size = kLabelSize, .weight = QFont::Medium},
      .tab = {.size = kLabelSize,
              .weight = QFont::Medium,
              .caps = QFont::AllUppercase},
      .label = {.size = kLabelSize,
                .weight = QFont::Medium,
                .caps = QFont::AllUppercase,
                .letterSpacing = kLabelSpacing,
                .color = Colors::SecondaryTextColor},
      .mono = {.size = kLabelSize, .monospace = true},
      .caption = {.size = kCaptionSize, .color = Colors::SecondaryTextColor},
      .figure = {.size = kCaptionSize,
                 .tabular = true,
                 .color = Colors::SecondaryTextColor},
      .newBadge = {.size = kNewSize,
                   .weight = QFont::Bold,
                   .letterSpacing = kNewSpacing,
                   .color = Colors::MainColor},
      .link = {.size = kBodySize,
               .underline = true,
               .color = Colors::VulkanMist},
      .marked = {.size = kBodySize,
                 .marked = true,
                 .markTransparency = kDarkMarkTransparency},
      // Over a picture, the video or a dark pill: white in both themes.
      .badge = {.size = kBadgeSize, .overPicture = true, .depth = kBadgeDepth},
      .picture = {.size = kBodySize, .overPicture = true},
      .smallPicture = {.size = kLabelSize, .overPicture = true},
      .toast = {.size = kSecondarySize, .overPicture = true},
      .clock = {.size = kSecondarySize,
                .weight = QFont::Bold,
                .overPicture = true},
      .smallClock = {.size = kLabelSize,
                     .weight = QFont::Bold,
                     .overPicture = true},
      .tag = {.size = kCaptionSize,
              .weight = QFont::Medium,
              .overPicture = true},
      .pictureCaption = {.size = kCaptionSize,
                         .color = Colors::DimTextColor,
                         .overPicture = true},
      .duration = {.size = kBadgeSize, .overPicture = true},
      .coverCount = {.size = kNameSize,
                     .weight = QFont::Bold,
                     .overPicture = true},
      .gesture = {.size = kDisplaySize,
                  .weight = QFont::Bold,
                  .overPicture = true},
      .count = {.size = kCountSize, .weight = QFont::Bold, .overPicture = true},
      .smallCount = {.size = kSmallCountSize,
                     .weight = QFont::Bold,
                     .overPicture = true},
  };

  /**
   * --- The light version ---------------------------------------------------
   * The dark table with what the white ground needs changed: links in the
   * indigo (the mist would vanish on white), the mark the mist, opaque,
   * under the navy ink, and the badge's shadow as dark as in dark (the
   * light theme's shadows are this much fainter: Render::shadowColor).
   * (A lambda: a member function isn't defined until the class ends.)
   */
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

  /** The table of a theme. */
  static constexpr const Theme& of(bool light) {
    return light ? kLight : kDark;
  }
};

}  // namespace owl::presentation::style

#endif  // TEXTVALUES_H
