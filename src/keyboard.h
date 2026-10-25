// SPDX-License-Identifier: BSD-3-Clause

#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <qqmlregistration.h>

#include <QGuiApplication>
#include <QInputMethod>
#include <QObject>

// The on-screen keyboard for QML: Qt.inputMethod comes as a plain QObject to
// QML's compiler, so its show() and hide() can't be compiled; these can. For
// the search fields and the dialogs that type a name or a link.
class Keyboard : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  Q_INVOKABLE void show() { QGuiApplication::inputMethod()->show(); }
  Q_INVOKABLE void hide() { QGuiApplication::inputMethod()->hide(); }
};

#endif  // KEYBOARD_H
