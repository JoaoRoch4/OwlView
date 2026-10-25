// SPDX-License-Identifier: BSD-3-Clause

#include "keyboard.h"

#include <QGuiApplication>
#include <QInputMethod>

void Keyboard::show() { QGuiApplication::inputMethod()->show(); }

void Keyboard::hide() { QGuiApplication::inputMethod()->hide(); }

#include "moc_keyboard.cpp"  // IWYU pragma: keep
