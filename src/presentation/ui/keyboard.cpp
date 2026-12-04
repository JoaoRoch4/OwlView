// SPDX-License-Identifier: BSD-3-Clause

#include "keyboard.h"

#include <QGuiApplication>
#include <QInputMethod>

namespace owl::presentation::ui {

void Keyboard::show() { QGuiApplication::inputMethod()->show(); }

void Keyboard::hide() { QGuiApplication::inputMethod()->hide(); }

}  // namespace owl::presentation::ui

#include "moc_keyboard.cpp"  // IWYU pragma: keep
