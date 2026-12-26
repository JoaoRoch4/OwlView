// SPDX-License-Identifier: BSD-3-Clause

#include "drawtext.h"

#include <QFontDatabase>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QStringList>
#include <QStyleHints>

#include "applogcalls.h"
#include "preferences.h"
#include "resourceaddresses.h"

namespace owl::presentation::style {

namespace {

/**
 * A colour as StyledText reads it. That is `#rrggbb`, or `#aarrggbb` when
 * see-through.
 */
QString nameOf(const QColor& color) {
  return color.alpha() == 255 ? color.name() : color.name(QColor::HexArgb);
}

/** text, escaped, inside a tag. */
QString wrapped(const QString& tag, const QString& text) {
  return QStringLiteral("<%1>%2</%1>").arg(tag, text.toHtmlEscaped());
}

}  // namespace

DrawText::DrawText(QObject* parent) : Draw(parent) {
  // Every text is drawn again as the theme changes, the system's scheme
  // included (as DrawWindows' windows): the other table, the other half.
  owl::core::Preferences* prefs = owl::core::Preferences::instance();
  if (prefs != nullptr) {
    connect(prefs, &owl::core::Preferences::themeChanged, this,
            &Draw::styleChanged);
  }
  if (QGuiApplication::instance() != nullptr) {
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged,
            this, &Draw::styleChanged);
  }
}

DrawText::~DrawText() = default;

void DrawText::drawEveryTextAsCurves() {
  QQuickWindow::setTextRenderType(QQuickWindow::CurveTextRendering);
  const int emoji =
      QFontDatabase::addApplicationFont(QStringLiteral(OWL_EMOJI_FONT));
  const QStringList ours = QFontDatabase::applicationFontFamilies(emoji);
  if (ours.isEmpty()) {
    owl::core::applog::warning(owl::core::applog::kUi,
                               "text: no {}, the system's emoji stand in",
                               QStringLiteral(OWL_EMOJI_FONT));
    return;
  }
  // The system's after ours, for the emoji it hasn't (in a video's title).
  QFontDatabase::setApplicationEmojiFontFamilies(
      ours + QStringList{QStringLiteral("Noto Color Emoji")});
}

const TextValues::Style& DrawText::style() const {
  return TextValues::of(Colors::lightTheme()).*styleOf();
}

QFont DrawText::font() const {
  const TextValues::Style& style = this->style();
  // Nothing set but what the style says differs from a plain text (a
  // QFont's resolve mask): a Label resolves the rest against where it sits,
  // as when the QML said font.pixelSize alone, so a text inside a Material
  // button keeps the button's medium weight; a Text takes the app's.
  QFont font;
  if (style.monospace) {
    font.setFamilies({QStringLiteral("monospace")});
    font.setStyleHint(QFont::Monospace);
  }
  font.setPixelSize(style.size);
  if (style.weight != QFont::Normal) font.setWeight(style.weight);
  if (style.italic) font.setItalic(true);
  if (style.underline) font.setUnderline(true);
  if (style.strikeout) font.setStrikeOut(true);
  if (style.caps != QFont::MixedCase) font.setCapitalization(style.caps);
  if (style.letterSpacing != 0) {
    font.setLetterSpacing(QFont::AbsoluteSpacing, style.letterSpacing);
  }
  if (style.tabular) font.setFeature(QFont::Tag("tnum"), 1);
  return font;
}

QColor DrawText::half(Colors::Color role) const {
  return style().overPicture ? Colors::darkOf(role) : Colors::of(role);
}

QColor DrawText::ink(Colors::Color role) const {
  QColor color = half(role);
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

}  // namespace owl::presentation::style

#include "moc_drawtext.cpp"  // IWYU pragma: keep
