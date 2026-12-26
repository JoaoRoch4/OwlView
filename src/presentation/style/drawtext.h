// SPDX-License-Identifier: BSD-3-Clause

#ifndef DRAWTEXT_H
#define DRAWTEXT_H

#include <qqmlregistration.h>

#include <QColor>
#include <QFont>
#include <QObject>
#include <QString>

#include "colors.h"
#include "draw.h"
#include "textvalues.h"

namespace owl::presentation::style {

/**
 * Every text of the app, as a kind of Draw (the user's request of
 * 2026-11-29: "crie uma classe text filha de draw contendo vários métodos de
 * formatação como bold, italic, font, size, color, opacity, shadow,
 * transparency, sublinhado, marcado, hyperlink e outras"): the style of a
 * whole text (its font, colour, opacity, transparency, shadow, underline,
 * strikeout, mark and links' colour), each value read from TextValues'
 * constexpr tables, and pieces of styled text to put inside one (inBold,
 * inLink…). QML only passes the kind on ("no qml só passa a variável"):
 * font: BodyText.font, or DrawnText { look: BodyText }, which draws the
 * shadow and the mark too.
 *
 * The theme picks the table (TextValues::kDark or its light version,
 * kLight) as it changes, and styleChanged draws every text again.
 *
 * DrawText                (abstract: one of TextValues' styles)
 * ├── DisplayText         22 medium: the Home's title
 * ├── PromptText          24: the empty player's prompt
 * ├── TitleText           18: a dialog's or window's title
 * ├── HeadingText         18 bold: a panel's title
 * ├── NameText            16: a row's name, a field
 * ├── StrongNameText      16 bold: a playlist over its list
 * ├── BodyText            15: a setting, a choice, a value
 * ├── HintText            15 grey: what is empty
 * ├── SubheadText         15 bold, highlight: Info's blocks
 * ├── ButtonText          15 medium: a dialog's button
 * ├── SmallText           14: a line's name, a choice
 * ├── SecondaryText       14 grey: a second line
 * ├── ActionText          14 medium: "Copy all"
 * ├── DetailText          13 grey: under a name
 * ├── ChipText            13 medium: a chip, a place
 * ├── TabText             13 medium, CAPS: a playlist tab
 * ├── LabelText           13 medium, CAPS, spaced, grey
 * ├── MonoText            13 monospace: a token
 * ├── CaptionText         12 grey: a detail, a count
 * ├── FigureText          12 grey, tabular: a duration
 * ├── NewBadgeText        10 bold, spaced: NEW
 * ├── LinkText            15 underlined, a link's colour
 * ├── MarkedText          15 with a mark ("marcado")
 * │   over a picture, the video or a dark pill: white in both themes
 * ├── BadgeText           11 with a shadow
 * ├── PictureText         15: a tile's name, the speed
 * ├── SmallPictureText    13: a small tile's name
 * ├── ToastText           14: the toast
 * ├── ClockText           14 bold: the times, the bubble
 * ├── SmallClockText      13 bold: the compact times
 * ├── TagText             12 medium: a tile's chip
 * ├── PictureCaptionText  12 dim: a download's detail
 * ├── DurationText        11: a thumbnail's time
 * ├── CoverCountText      16 bold: a cover's count
 * ├── GestureText         22 bold: a gesture, restart
 * ├── CountText           9 bold: a tab's count
 * └── SmallCountText      8 bold: the rail's count
 *
 * The kinds are QML singletons: they hold no state of their own, and a text
 * sits in every delegate of a list. Their base is a Draw for the values it
 * shares with every surface: the mark's corners (radius), the colour
 * (tone), and the shadow, which falls away from the lamp as every shadow
 * does (Render).
 */
class DrawText : public owl::presentation::style::Draw {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("DrawText is abstract: use one of its kinds (BodyText…)")
  /**
   * The whole font in one (Text.font): size, weight, italic, underline,
   * strikeout, capitals and spacing; the app's own family but for MonoText.
   */
  Q_PROPERTY(QFont font READ font NOTIFY styleChanged FINAL)
  /** The same, one by one. */
  Q_PROPERTY(QString family READ family NOTIFY styleChanged FINAL)
  Q_PROPERTY(int size READ size NOTIFY styleChanged FINAL)
  Q_PROPERTY(int weight READ weight NOTIFY styleChanged FINAL)
  Q_PROPERTY(bool bold READ bold NOTIFY styleChanged FINAL)
  Q_PROPERTY(bool italic READ italic NOTIFY styleChanged FINAL)
  Q_PROPERTY(bool underline READ underline NOTIFY styleChanged FINAL)
  Q_PROPERTY(bool strikeout READ strikeout NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal letterSpacing READ letterSpacing NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal lineHeight READ lineHeight NOTIFY styleChanged FINAL)
  /** Its digits all as wide (the font's "tnum"). */
  Q_PROPERTY(bool tabular READ tabular NOTIFY styleChanged FINAL)
  /** Drawn as its curves (Text.CurveRendering), not a distance field. */
  Q_PROPERTY(bool vector READ vector NOTIFY styleChanged FINAL)
  /** The letters' colour, as see-through as transparency says. */
  Q_PROPERTY(QColor color READ color NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal transparency READ transparency NOTIFY styleChanged FINAL)
  /**
   * The same letters in a state's colour, as see-through and, over a
   * picture, as white-based as its own: color: current ? SmallText.color
   * : SmallText.dimColor. What is chosen or current (the ink), what is
   * second (grey), what is not chosen (dim), an error, the highlight.
   */
  Q_PROPERTY(QColor strongColor READ strongColor NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor quietColor READ quietColor NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor dimColor READ dimColor NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor errorColor READ errorColor NOTIFY styleChanged FINAL)
  Q_PROPERTY(
      QColor highlightColor READ highlightColor NOTIFY styleChanged FINAL)
  /**
   * Whether it lies over a picture (its colours the dark half in both
   * themes).
   */
  Q_PROPERTY(bool overPicture READ overPicture NOTIFY styleChanged FINAL)
  /** The whole text's (Item.opacity), its shadow and mark too. */
  Q_PROPERTY(qreal opacity READ opacity NOTIFY styleChanged FINAL)
  /** A link's colour inside it (Text.linkColor, with inLink's pieces). */
  Q_PROPERTY(QColor linkColor READ linkColor NOTIFY styleChanged FINAL)
  /**
   * The mark behind it: whether, its colour, its room around the letters
   * (its corners are Draw's radius).
   */
  Q_PROPERTY(bool marked READ marked NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor markColor READ markColor NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal markPadding READ markPadding CONSTANT FINAL)

 public:
  explicit DrawText(QObject* parent = nullptr);
  ~DrawText() override;

  /**
   * Every text of every window as its TrueType curves on the GPU
   * (QQuickWindow::CurveTextRendering; the user's choice of 2026-11-29,
   * "texto vetorial sem perda ... sem pixels"), the ones no kind draws yet
   * too: before the QML loads (main.cpp), since an item reads it when made.
   * The emoji that stand for a file's name (EmojiNames) as well ("o texto do
   * app tem que ser true type, ta? Vetorizado", 2026-12-26): from outlines, by
   * a font of the app's (ui/emoji/make_emoji.py). Android's are bitmaps.
   */
  static void drawEveryTextAsCurves();

  /** Which of a table's styles this kind is. */
  using StyleOf = TextValues::Style TextValues::Theme::*;
  virtual StyleOf styleOf() const = 0;
  /**
   * Its style in the theme in use: the light version's or the dark one's.
   * Every value below reads it (a test's kind gives its own).
   */
  virtual const TextValues::Style& style() const;

  /**
   * Only what the style says differs from a plain text, as the QML's
   * font.pixelSize: … lines did: the rest (the family, a button's weight)
   * comes from where the text sits.
   */
  QFont font() const;
  QString family() const { return font().family(); }
  int size() const { return style().size; }
  int weight() const { return style().weight; }
  bool bold() const { return font().bold(); }
  bool italic() const { return style().italic; }
  bool underline() const { return style().underline; }
  bool strikeout() const { return style().strikeout; }
  qreal letterSpacing() const { return style().letterSpacing; }
  qreal lineHeight() const { return style().lineHeight; }
  bool vector() const { return style().vector; }
  bool tabular() const { return style().tabular; }
  QColor color() const { return ink(style().color); }
  QColor strongColor() const { return ink(Colors::SecondaryColor); }
  QColor quietColor() const { return ink(Colors::SecondaryTextColor); }
  QColor dimColor() const { return ink(Colors::DimTextColor); }
  QColor errorColor() const { return ink(Colors::ErrorColor); }
  QColor highlightColor() const { return ink(Colors::HighlightColor); }
  bool overPicture() const { return style().overPicture; }
  qreal transparency() const { return style().transparency; }
  qreal opacity() const { return style().opacity; }
  QColor linkColor() const { return half(style().link); }
  bool marked() const { return style().marked; }
  QColor markColor() const;
  qreal markPadding() const { return TextValues::kMarkPadding; }

  /** Draw's: the mark's corners, the letters' colour, the shadow. */
  qreal radius() const override { return TextValues::kMarkRadius; }
  QColor tone() const override { return color(); }
  qreal depth() const override { return style().depth; }
  qreal shadowStrength() const override { return style().shadowStrength; }

  /**
   * Pieces of styled text (Text.StyledText), to put inside a text:
   * qsTr("Saved %1").arg(BodyText.inBold(name)). Each escapes its text (a
   * file's name is never markup), so pieces sit side by side, never one
   * inside another. A link's colour is the text's linkColor; a tap on it
   * gives Text.linkActivated (DrawnText opens it).
   */
  Q_INVOKABLE QString inBold(const QString& text) const;
  Q_INVOKABLE QString inItalic(const QString& text) const;
  Q_INVOKABLE QString inUnderline(const QString& text) const;
  Q_INVOKABLE QString inStrikeout(const QString& text) const;
  Q_INVOKABLE QString inColor(const QString& text, const QColor& color) const;
  /** An empty text shows the address itself. */
  Q_INVOKABLE QString inLink(const QString& url, const QString& text) const;

 private:
  /** role's colour in the theme in use; the dark half over a picture. */
  QColor half(Colors::Color role) const;
  /** The letters in role's colour, as see-through as transparency says. */
  QColor ink(Colors::Color role) const;
};

/** 22 medium: the Home's title. */
class DisplayText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::display; }
};

/** 24: the empty player's "Click here". */
class PromptText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::prompt; }
};

/** 18: a dialog's, popup's or window's title. */
class TitleText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::title; }
};

/** 18 bold: a panel's title (Info, Playlists, Rename). */
class HeadingText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::heading; }
};

/** 16: a row's name (a folder, a playlist), a field. */
class NameText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::name; }
};

/** 16 bold: a playlist's name over its list. */
class StrongNameText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::strongName; }
};

/** 15: a setting, a choice, a value, a field. */
class BodyText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::body; }
};

/** 15 grey: what is empty, an explanation. */
class HintText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::hint; }
};

/** 15 bold, the highlight: a block's title in Info. */
class SubheadText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::subhead; }
};

/** 15 medium: a dialog's button. */
class ButtonText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::button; }
};

/** 14: a line's name, a choice, a button's text. */
class SmallText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::small; }
};

/** 14 grey: a second line, "Copied". */
class SecondaryText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::secondary; }
};

/** 14 medium: a small button ("Copy all"). */
class ActionText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::action; }
};

/** 13 grey: the line under a name (a count). */
class DetailText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::detail; }
};

/** 13 medium: a chip, a place, the rail's names. */
class ChipText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::chip; }
};

/** 13 medium, UPPERCASE: a playlist's tab. */
class TabText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::tab; }
};

/** 13 medium, UPPERCASE, spaced, grey: a section, a tab. */
class LabelText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::label; }
};

/** 13 monospace: a token. */
class MonoText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::mono; }
};

/** 12 grey: a detail, a subtitle, a count. */
class CaptionText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::caption; }
};

/** 12 grey, tabular digits: a duration in a list. */
class FigureText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::figure; }
};

/** 10 bold, spaced, the ground's colour: NEW. */
class NewBadgeText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::newBadge; }
};

/** 15, a link's colour, underlined. */
class LinkText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::link; }
};

/** 15, with a mark behind ("marcado"). */
class MarkedText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::marked; }
};

/** 11 over a picture, with a shadow. */
class BadgeText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::badge; }
};

/** 15 over a picture or the video: a tile's name, the speed. */
class PictureText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::picture; }
};

/** 13 over a picture: a small tile's name. */
class SmallPictureText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::smallPicture; }
};

/** 14 over the toast's dark pill. */
class ToastText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::toast; }
};

/** 14 bold over the video: the times, the seek bubble. */
class ClockText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::clock; }
};

/** 13 bold over the video: the compact bar's times. */
class SmallClockText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::smallClock; }
};

/** 12 medium over a picture: a tile's chip. */
class TagText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::tag; }
};

/** 12 dim over a picture: a download tile's detail. */
class PictureCaptionText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override {
    return &TextValues::Theme::pictureCaption;
  }
};

/** 11 over a picture: a thumbnail's duration or time. */
class DurationText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::duration; }
};

/** 16 bold over a playlist's cover: its count. */
class CoverCountText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::coverCount; }
};

/** 22 bold over the video: a gesture's value, restart. */
class GestureText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::gesture; }
};

/** 9 bold on the badge's violet: a tab's count. */
class CountText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::count; }
};

/** 8 bold on the badge's violet: the rail's count. */
class SmallCountText : public owl::presentation::style::DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::smallCount; }
};

}  // namespace owl::presentation::style

#endif  // DRAWTEXT_H
