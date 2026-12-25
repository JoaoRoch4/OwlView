// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_CONNECTION_BRIDGE_SYSTEMREPORTS_H
#define OWL_CONNECTION_BRIDGE_SYSTEMREPORTS_H

#include <QByteArray>
#include <QString>

/**
 * @file
 * What Android says of the app and only its shell may ask, for the debug
 * bridge's GET /debug/system/<name> (the user, 2026-12-22: "complementa a
 * ponte de debug pelo shisuku"): why it was killed, its memory, frames and
 * threads. The shell is the phone's own ADB's or Shizuku's, without a computer
 * (SystemReports.kt); debug.mts has the names and ShellReports.kt the commands,
 * which only read.
 */
namespace owl::connection::bridge::systemreports {

/** Why there is no report now, in words; empty when there can be. */
QString missing();

/** The report name, as UTF-8 text. It waits, up to 30 s: never on the GUI. */
QByteArray read(const QString& name);

/** The app is closing: a read() on its way returns now, and later ones too. */
void stop();

}  // namespace owl::connection::bridge::systemreports

#endif  // OWL_CONNECTION_BRIDGE_SYSTEMREPORTS_H
