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

// Every text of the app, as a kind of Draw (the user's request of
// 2026-11-29: "crie uma classe text filha de draw contendo vários métodos de
// formatação como bold, italic, font, size, color, opacity, shadow,
// transparency, sublinhado, marcado, hyperlink e outras"): the style of a
// whole text (its font, colour, opacity, transparency, shadow, underline,
// strikeout, mark and links' colour), each value read from TextValues'
// constexpr tables, and pieces of styled text to put inside one (inBold,
// inLink…). QML only passes the kind on ("no qml só passa a variável"):
// font: BodyText.font, or DrawnText { look: BodyText }, which draws the
// shadow and the mark too.
//
// The theme picks the table (TextValues::kDark or its light version,
// kLight) as it changes, and styleChanged draws every text again.
//
// DrawText                (abstract: one of TextValues' styles)
// ├── DisplayText    22 bold     the Home's title, the gestures' badge
// ├── TitleText      18 medium   a dialog's or popup's title
// ├── NameText       16          a row's name (a folder, a playlist)
// ├── BodyText       15          text, a choice, a button
// ├── SecondaryText  14 grey     a second line, a toast
// ├── LabelText      13 medium, UPPERCASE, spaced: a section, a tab
// ├── CaptionText    12 grey     a count, a detail
// ├── BadgeText      11 over a picture, with a shadow: its format
// ├── LinkText       15 a link's colour, underlined
// ├── MarkedText     15 with a mark behind ("marcado")
// └── MonoText       13 monospace (a log)
//
// The kinds are QML singletons: they hold no state of their own, and a text
// sits in every delegate of a list. Their base is a Draw for the values it
// shares with every surface: the mark's corners (radius), the colour
// (tone), and the shadow, which falls away from the lamp as every shadow
// does (Render).
class DrawText : public Draw {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("DrawText is abstract: use one of its kinds (BodyText…)")
  // The whole font in one (Text.font): size, weight, italic, underline,
  // strikeout, capitals and spacing; the app's own family but for MonoText.
  Q_PROPERTY(QFont font READ font NOTIFY styleChanged FINAL)
  // The same, one by one.
  Q_PROPERTY(QString family READ family NOTIFY styleChanged FINAL)
  Q_PROPERTY(int size READ size NOTIFY styleChanged FINAL)
  Q_PROPERTY(int weight READ weight NOTIFY styleChanged FINAL)
  Q_PROPERTY(bool bold READ bold NOTIFY styleChanged FINAL)
  Q_PROPERTY(bool italic READ italic NOTIFY styleChanged FINAL)
  Q_PROPERTY(bool underline READ underline NOTIFY styleChanged FINAL)
  Q_PROPERTY(bool strikeout READ strikeout NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal letterSpacing READ letterSpacing NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal lineHeight READ lineHeight NOTIFY styleChanged FINAL)
  // Drawn as its curves (Text.CurveRendering), not a distance field.
  Q_PROPERTY(bool vector READ vector NOTIFY styleChanged FINAL)
  // The letters' colour, as see-through as transparency says.
  Q_PROPERTY(QColor color READ color NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal transparency READ transparency NOTIFY styleChanged FINAL)
  // The whole text's (Item.opacity), its shadow and mark too.
  Q_PROPERTY(qreal opacity READ opacity NOTIFY styleChanged FINAL)
  // A link's colour inside it (Text.linkColor, with inLink's pieces).
  Q_PROPERTY(QColor linkColor READ linkColor NOTIFY styleChanged FINAL)
  // The mark behind it: whether, its colour, its room around the letters
  // (its corners are Draw's radius).
  Q_PROPERTY(bool marked READ marked NOTIFY styleChanged FINAL)
  Q_PROPERTY(QColor markColor READ markColor NOTIFY styleChanged FINAL)
  Q_PROPERTY(qreal markPadding READ markPadding CONSTANT FINAL)

 public:
  explicit DrawText(QObject* parent = nullptr);
  ~DrawText() override;

  // Every text of every window as its TrueType curves on the GPU
  // (QQuickWindow::CurveTextRendering; the user's choice of 2026-11-29,
  // "texto vetorial sem perda ... sem pixels"), the ones no kind draws yet
  // too: before the QML loads (main.cpp), since an item reads it when made.
  static void drawEveryTextAsCurves();

  // Which of a table's styles this kind is.
  using StyleOf = TextValues::Style TextValues::Theme::*;
  virtual StyleOf styleOf() const = 0;
  // Its style in the theme in use: the light version's or the dark one's.
  // Every value below reads it (a test's kind gives its own).
  virtual const TextValues::Style& style() const;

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
  QColor color() const;
  qreal transparency() const { return style().transparency; }
  qreal opacity() const { return style().opacity; }
  QColor linkColor() const { return half(style().link); }
  bool marked() const { return style().marked; }
  QColor markColor() const;
  qreal markPadding() const { return TextValues::kMarkPadding; }

  // Draw's: the mark's corners, the letters' colour, the shadow.
  qreal radius() const override { return TextValues::kMarkRadius; }
  QColor tone() const override { return color(); }
  qreal depth() const override { return style().depth; }
  qreal shadowStrength() const override { return style().shadowStrength; }

  // Pieces of styled text (Text.StyledText), to put inside a text:
  // qsTr("Saved %1").arg(BodyText.inBold(name)). Each escapes its text (a
  // file's name is never markup), so pieces sit side by side, never one
  // inside another. A link's colour is the text's linkColor; a tap on it
  // gives Text.linkActivated (DrawnText opens it).
  Q_INVOKABLE QString inBold(const QString& text) const;
  Q_INVOKABLE QString inItalic(const QString& text) const;
  Q_INVOKABLE QString inUnderline(const QString& text) const;
  Q_INVOKABLE QString inStrikeout(const QString& text) const;
  Q_INVOKABLE QString inColor(const QString& text, const QColor& color) const;
  // An empty text shows the address itself.
  Q_INVOKABLE QString inLink(const QString& url, const QString& text) const;

 private:
  // role's colour in the theme in use; the dark half over a picture.
  QColor half(Colors::Color role) const;
};

// A title as large as the Home's, bold.
class DisplayText : public DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::display; }
};

// A dialog's or popup's title.
class TitleText : public DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::title; }
};

// A row's name: a folder, a playlist.
class NameText : public DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::name; }
};

// Text: a choice, a button, a list's names.
class BodyText : public DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::body; }
};

// A second line under a name, a toast: grey.
class SecondaryText : public DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::secondary; }
};

// A section's label, a tab's title: uppercase and spaced.
class LabelText : public DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::label; }
};

// A count, a detail: small and grey.
class CaptionText : public DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::caption; }
};

// Over a picture (a video's format in its corner): small, white in both
// themes, standing over it with a shadow.
class BadgeText : public DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::badge; }
};

// A text that is a link: its colour, underlined.
class LinkText : public DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::link; }
};

// A text with a highlighter's mark behind it ("marcado").
class MarkedText : public DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::marked; }
};

// Monospace: a log, a code.
class MonoText : public DrawText {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using DrawText::DrawText;
  StyleOf styleOf() const override { return &TextValues::Theme::mono; }
};

#endif  // DRAWTEXT_H
