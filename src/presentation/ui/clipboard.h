// SPDX-License-Identifier: BSD-3-Clause

#ifndef CLIPBOARD_H
#define CLIPBOARD_H

#include <qqmlregistration.h>

#include <QObject>
#include <QString>

namespace owl::presentation::ui {

/**
 * The system clipboard for QML, which has none of its own: the info
 * window's "copy" (a tap on a row, or all of it: InfoReader::text()). Its
 * definitions are in a .cpp of their own, so clangd takes this header's flags
 * from it (2026-10-25: from another target's source it found no
 * qqmlregistration.h).
 */
class Clipboard : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  Q_INVOKABLE void setText(const QString& text);
};

}  // namespace owl::presentation::ui

#endif  // CLIPBOARD_H
