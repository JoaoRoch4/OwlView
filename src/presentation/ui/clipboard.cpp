// SPDX-License-Identifier: BSD-3-Clause

#include "clipboard.h"

#include <QClipboard>
#include <QGuiApplication>

namespace owl::presentation::ui {

void Clipboard::setText(const QString& text) {
  QGuiApplication::clipboard()->setText(text);
}

}  // namespace owl::presentation::ui

#include "moc_clipboard.cpp"  // IWYU pragma: keep
