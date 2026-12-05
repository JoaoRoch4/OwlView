// SPDX-License-Identifier: BSD-3-Clause

#ifndef DEBUGLOG_H
#define DEBUGLOG_H

#include <QList>
#include <QString>
#include <QtGlobal>

/**
 * @file
 * The debug app's log in memory, for the debug bridge's /debug/log
 * (docs/superpowers/specs/2026-11-18-ponte-de-debug-design.md): every
 * qDebug/qInfo/qWarning/qCritical and QML console line, numbered from 1,
 * the newest `capacity` of them kept. The handler before it (the logcat's,
 * on Android) still gets every line. Any thread.
 */
namespace owl::core::debuglog {

struct Line {
  qint64 seq = 0;
  QString time; /**< "HH:mm:ss.zzz", local. */
  QString text;
};

/** Chains the message handler; once (a second call changes nothing). */
void install(int capacity = 500);
/** The lines after seq, oldest first. */
QList<Line> since(qint64 seq);
/** The newest line's seq; 0 before any. */
qint64 last();

}  // namespace owl::core::debuglog

#endif  // DEBUGLOG_H
