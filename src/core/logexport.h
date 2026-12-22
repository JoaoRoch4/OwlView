// SPDX-License-Identifier: BSD-3-Clause

#ifndef LOGEXPORT_H
#define LOGEXPORT_H

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <expected>

/**
 * @file
 * The log handed to the user as one file (the user, 2026-12-22: "Faz um
 * botão que exporta o log do AllView para um arquivo e também faz o log
 * capturar, se possível, o logcat do Android").
 */
namespace owl::core::logexport {

/**
 * Writes `OwlView-log-<yyyyMMdd>-<HHmmss>.txt` in folder (made if missing):
 * the run's whole file, run, then system, what Android logged of the app
 * (nothing when empty). The file's path, or why not. It reads and writes the
 * disk: never on the GUI thread.
 */
std::expected<QString, QString> write(const QString& folder, const QString& run,
                                      const QByteArray& system,
                                      const QDateTime& now);

}  // namespace owl::core::logexport

#endif  // LOGEXPORT_H
