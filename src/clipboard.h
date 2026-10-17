// SPDX-License-Identifier: BSD-3-Clause

#ifndef CLIPBOARD_H
#define CLIPBOARD_H

#include <qqmlregistration.h>

#include <QClipboard>
#include <QGuiApplication>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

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

  // [{label, value}] as "label: value" lines.
  Q_INVOKABLE void setLines(const QVariantList& lines) {
    setText(linesText(lines).join(QLatin1Char('\n')));
  }

  // MediaInfo's [{title, rows: [{label, value}]}]: each title, then its
  // lines, a blank line between sections.
  Q_INVOKABLE void setSections(const QVariantList& sections) {
    QStringList blocks;
    for (const QVariant& section : sections) {
      const QVariantMap map = section.toMap();
      blocks.append(
          map.value("title").toString() + QLatin1Char('\n') +
          linesText(map.value("rows").toList()).join(QLatin1Char('\n')));
    }
    setText(blocks.join(QStringLiteral("\n\n")));
  }

 private:
  static QStringList linesText(const QVariantList& lines) {
    QStringList text;
    for (const QVariant& line : lines) {
      const QVariantMap map = line.toMap();
      text.append(map.value("label").toString() + QStringLiteral(": ") +
                  map.value("value").toString());
    }
    return text;
  }
};

#endif  // CLIPBOARD_H
