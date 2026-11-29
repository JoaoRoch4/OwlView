// SPDX-License-Identifier: BSD-3-Clause

#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <qqmlregistration.h>

#include <QObject>

#include "qtobj.h"

/**
 * The on-screen keyboard for QML: Qt.inputMethod comes as a plain QObject to
 * QML's compiler, so its show() and hide() can't be compiled; these can. For
 * the search fields and the dialogs that type a name or a link. Defined in
 * keyboard.cpp, which clangd takes this header's flags from.
 */
class Keyboard : public QtObj {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QtObj::QtObj;

  Q_INVOKABLE void show();
  Q_INVOKABLE void hide();
};

#endif  // KEYBOARD_H
