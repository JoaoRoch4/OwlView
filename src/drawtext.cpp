// SPDX-License-Identifier: BSD-3-Clause

#include "drawtext.h"

#include <QGuiApplication>
#include <QQuickWindow>
#include <QStringList>
#include <QStyleHints>

#include "preferences.h"

namespace {

// A colour as StyledText reads it: #rrggbb, or #aarrggbb when see-through.
QString nameOf(const QColor& color) {
  return color.alpha() == 255 ? color.name() : color.name(QColor::HexArgb);
}

// text, escaped, inside a tag.
QString wrapped(const QString& tag, const QString& text) {
  return QStringLiteral("<%1>%2</%1>").arg(tag, text.toHtmlEscaped());
}

}  // namespace

DrawText::DrawText(QObject* parent) : Draw(parent) {
  // Every text is drawn again as the theme changes, the system's scheme
  // included (as DrawWindows' windows): the other table, the other half.
  Preferences* prefs = Preferences::instance();
  if (prefs != nullptr) {
    connect(prefs, &Preferences::themeChanged, this, &Draw::styleChanged);
  }
  if (QGuiApplication::instance() != nullptr) {
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged,
            this, &Draw::styleChanged);
  }
}

DrawText::~DrawText() = default;

void DrawText::drawEveryTextAsCurves() {
  QQuickWindow::setTextRenderType(QQuickWindow::CurveTextRendering);
}

const TextValues::Style& DrawText::style() const {
  return TextValues::of(Colors::lightTheme()).*styleOf();
}

QFont DrawText::font() const {
  const TextValues::Style& style = this->style();
  // The app's own font, with the style's values on top.
  QFont font;
  if (style.monospace) {
    font.setFamilies({QStringLiteral("monospace")});
    font.setStyleHint(QFont::Monospace);
  }
  font.setPixelSize(style.size);
  font.setWeight(style.weight);
  font.setItalic(style.italic);
  font.setUnderline(style.underline);
  font.setStrikeOut(style.strikeout);
  font.setCapitalization(style.caps);
  if (style.letterSpacing != 0) {
    font.setLetterSpacing(QFont::AbsoluteSpacing, style.letterSpacing);
  }
  return font;
}

QColor DrawText::half(Colors::Color role) const {
  const Colors::Pair& pair = Colors::pair(role);
  return Colors::lightTheme() && !style().overPicture ? pair.light : pair.dark;
}

QColor DrawText::color() const {
  QColor color = half(style().color);
  color.setAlphaF(color.alphaF() *
                  static_cast<float>(1 - style().transparency));
  return color;
}

QColor DrawText::markColor() const {
  if (!style().marked) return Qt::transparent;
  QColor color = half(style().mark);
  color.setAlphaF(color.alphaF() *
                  static_cast<float>(1 - style().markTransparency));
  return color;
}

QString DrawText::inBold(const QString& text) const {
  return wrapped(QStringLiteral("b"), text);
}

QString DrawText::inItalic(const QString& text) const {
  return wrapped(QStringLiteral("i"), text);
}

QString DrawText::inUnderline(const QString& text) const {
  return wrapped(QStringLiteral("u"), text);
}

QString DrawText::inStrikeout(const QString& text) const {
  return wrapped(QStringLiteral("s"), text);
}

QString DrawText::inColor(const QString& text, const QColor& color) const {
  return QStringLiteral("<font color=\"%1\">%2</font>")
      .arg(nameOf(color), text.toHtmlEscaped());
}

QString DrawText::inLink(const QString& url, const QString& text) const {
  return QStringLiteral("<a href=\"%1\">%2</a>")
      .arg(url.toHtmlEscaped(), (text.isEmpty() ? url : text).toHtmlEscaped());
}

#include "moc_drawtext.cpp"  // IWYU pragma: keep
