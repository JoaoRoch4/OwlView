// SPDX-License-Identifier: BSD-3-Clause

#ifndef CLIPBOARD_H
#define CLIPBOARD_H

#include <qqmlregistration.h>

#include <QClipboard>
#include <QGuiApplication>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include "inforows.h"

// The system clipboard for QML, which has none of its own: the Info panels'
// "copy" (a tap on a line, or all of it).
class Clipboard : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  Q_INVOKABLE void setText(const QString& text) {
    QGuiApplication::clipboard()->setText(text);
  }

  // The lines as "label: value" lines.
  Q_INVOKABLE void setLines(const QList<InfoRow>& lines) {
    setText(linesText(lines).join(QLatin1Char('\n')));
  }

  // MediaInfo's sections: each title, then its lines, a blank line between
  // sections.
  Q_INVOKABLE void setSections(const QList<InfoSection>& sections) {
    QStringList blocks;
    for (const InfoSection& section : sections) {
      blocks.append(section.title + QLatin1Char('\n') +
                    linesText(section.rows).join(QLatin1Char('\n')));
    }
    setText(blocks.join(QStringLiteral("\n\n")));
  }

 private:
  static QStringList linesText(const QList<InfoRow>& lines) {
    QStringList text;
    for (const InfoRow& line : lines) {
      text.append(line.label + QStringLiteral(": ") + line.value);
    }
    return text;
  }
};

#endif  // CLIPBOARD_H
