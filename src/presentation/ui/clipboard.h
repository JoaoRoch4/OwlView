// SPDX-License-Identifier: BSD-3-Clause

#ifndef CLIPBOARD_H
#define CLIPBOARD_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include "inforows.h"

namespace owl::presentation::ui {

/**
 * The system clipboard for QML, which has none of its own: the Info panels'
 * "copy" (a tap on a line, or all of it). Its definitions are in a .cpp of
 * their own, so clangd takes this header's flags from it (2026-10-25: from
 * another target's source it found no qqmlregistration.h).
 */
class Clipboard : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  Q_INVOKABLE void setText(const QString& text);

  /** The lines as "label: value" lines. */
  Q_INVOKABLE void setLines(const QList<owl::presentation::ui::InfoRow>& lines);

  /**
   * MediaInfo's sections: each title, then its lines, a blank line between
   * sections.
   */
  Q_INVOKABLE void setSections(
      const QList<owl::presentation::ui::InfoSection>& sections);

 private:
  static QStringList linesText(const QList<InfoRow>& lines);
};

}  // namespace owl::presentation::ui

#endif  // CLIPBOARD_H
