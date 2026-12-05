// SPDX-License-Identifier: BSD-3-Clause

#ifndef LOGFILE_H
#define LOGFILE_H

#include <QDateTime>
#include <QString>
#include <QtGlobal>

/**
 * @file
 * The app's log on disk (AutorTodo, 2026-11-28: "crie um arquivo de texto
 * com log do app toda vez que for aberto com nível de severidade"). Every
 * run writes its own text file, `app-<yyyyMMdd>-<HHmmss>.log`, one line per
 * qDebug/qInfo/qWarning/qCritical/qFatal and QML console message, with its
 * time and severity ("10:05:07.042 [WARN] category: message"). The newest
 * runs are kept, the older ones removed. Lines are written by a thread of
 * their own, never the one that logs (no disk on the GUI thread: the ANRs
 * of 2026-10-18); the handler before it (the logcat's on Android, the
 * debug bridge's) still gets every line. On Android the folder is the
 * app's own on the shared storage (`Android/data/<package>/files/logs`),
 * which adb and a computer can read (main.cpp).
 */
namespace owl::core::logfile {

/**
 * The run's file in folder (made if missing), the newest keep runs kept;
 * chains the message handler and writes a first line saying where. Once:
 * false (and nothing changed) after the first call, or when the file can't
 * be opened. The first line names the app and its version
 * (QCoreApplication's: set them before).
 */
bool install(const QString& folder, int keep = 10);
/**
 * Where the app keeps its runs. On Android that is its folder on the shared
 * storage (`Android/data/<package>/files/logs`, the app-specific external
 * one), else the app's data folder's logs/.
 */
QString defaultFolder();
/** This run's file; empty before install(). */
QString path();
/** Waits until every line logged so far is in the file. */
void flush();

/** "DEBUG", "INFO", "WARN", "ERROR", "FATAL". */
QString severity(QtMsgType type);
/**
 * One line: the time, the severity, the category (unless the default one),
 * the message with its line breaks escaped.
 */
QString format(QtMsgType type, const QMessageLogContext& context,
               const QString& message, const QDateTime& when);
/** A run's file name. */
QString fileName(const QDateTime& start);
/** Removes all but the newest keep runs' files in folder. */
void prune(const QString& folder, int keep);

}  // namespace owl::core::logfile

#endif  // LOGFILE_H
