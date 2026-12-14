// SPDX-License-Identifier: BSD-3-Clause

#ifndef LOGFILE_H
#define LOGFILE_H

#include <owl/external/qt/log/logger.h>

#include <QDateTime>
#include <QString>
#include <QtGlobal>

/**
 * @file
 * The app's log on disk (AutorTodo, 2026-11-28: "crie um arquivo de texto
 * com log do app toda vez que for aberto com nível de severidade"). Every
 * run writes its own text file, `app-<yyyyMMdd>-<HHmmss>.log`, one line per
 * message of the app's log (src/core/applog/applog.h, whose sink write() is),
 * with its time and severity ("10:05:07.042 [WARN] category: message"). The
 * newest runs are kept, the older ones removed. Lines are written by a thread
 * of their own, never the one that logs (no disk on the GUI thread: the ANRs of
 * 2026-10-18). On Android the folder is the app's own on the shared storage
 * (`Android/data/<package>/files/logs`), which adb and a computer can read
 * (main.cpp).
 */
namespace owl::core::logfile {

/**
 * The run's file in folder (made if missing), the newest keep runs kept;
 * writes a first line saying where; write() reaches it from then on. Once:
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
/**
 * Kept for callers: the file is unbuffered, so a written line is with the
 * system already; AppLog::flush() waits for the log's thread.
 */
void flush();

/** "TRACE", "DEBUG", "INFO", "WARN", "ERROR". */
QString severity(owl::log::Level level);
/**
 * One line: the time, the severity, the category (unless empty), the
 * message with its line breaks escaped.
 */
QString format(const owl::external::qt::log::Record& record);

/**
 * The app's log's sink: record's line on its way to this run's file, off
 * the calling thread; nothing before install().
 */
void write(const owl::external::qt::log::Record& record);
/** A run's file name. */
QString fileName(const QDateTime& start);
/** Removes all but the newest keep runs' files in folder. */
void prune(const QString& folder, int keep);

}  // namespace owl::core::logfile

#endif  // LOGFILE_H
