// SPDX-License-Identifier: BSD-3-Clause

#include "clipboard.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QLatin1Char>

namespace owl::presentation::ui {

void Clipboard::setText(const QString& text) {
  QGuiApplication::clipboard()->setText(text);
}

void Clipboard::setLines(const QList<InfoRow>& lines) {
  setText(linesText(lines).join(QLatin1Char('\n')));
}

void Clipboard::setSections(const QList<InfoSection>& sections) {
  QStringList blocks;
  for (const InfoSection& section : sections) {
    blocks.append(section.title + QLatin1Char('\n') +
                  linesText(section.rows).join(QLatin1Char('\n')));
  }
  setText(blocks.join(QStringLiteral("\n\n")));
}

QStringList Clipboard::linesText(const QList<InfoRow>& lines) {
  QStringList text;
  for (const InfoRow& line : lines) {
    text.append(line.label + QStringLiteral(": ") + line.value);
  }
  return text;
}

}  // namespace owl::presentation::ui

#include "moc_clipboard.cpp"  // IWYU pragma: keep
