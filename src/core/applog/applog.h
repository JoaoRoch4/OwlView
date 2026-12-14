// SPDX-License-Identifier: BSD-3-Clause
#ifndef OWL_CORE_APPLOG_APPLOG_H
#define OWL_CORE_APPLOG_APPLOG_H

#include <owl/external/qt/log/bridge.h>
#include <owl/external/qt/log/fanout.h>
#include <owl/external/qt/log/logger.h>
#include <owl/external/qt/log/ring.h>

#include <QString>
#include <optional>

/**
 * @file
 * The app's log (docs/superpowers/specs/2026-12-14-janela-de-log-design.md):
 * owl-stl's owl::external::qt::log, with this run's file (logfile.h) and the
 * last lines in memory (the log window, /debug/log) as its sinks, and Qt's
 * own messages through its bridge. The app's code logs through log.h's
 * templates, never qDebug() and the others.
 */

namespace owl::core::applog {

namespace qlog = owl::external::qt::log;

/** How many lines the window and /debug/log can see. */
inline constexpr qsizetype kRingLines = 2000;

/**
 * The app's one log, made on first use: main() asks for it first, before
 * the application object, so Qt's earliest messages reach it.
 */
class AppLog {
 public:
  static AppLog& instance();

  AppLog(const AppLog&) = delete;
  AppLog& operator=(const AppLog&) = delete;

  [[nodiscard]] qlog::Logger& logger() { return logger_; }
  [[nodiscard]] qlog::Ring& ring() { return ring_; }

  /**
   * The level by its name ("debug", "info", "warning", "error", as
   * Preferences::logLevel keeps it); an unknown name leaves it. Whether it
   * was taken.
   */
  bool setLevelName(const QString& name);
  /** The level's name. */
  [[nodiscard]] QString levelName() const;

 private:
  AppLog();
  ~AppLog() = default;

  qlog::Logger logger_;
  qlog::Ring ring_;
  qlog::Fanout<2> fanout_;
  qlog::QtBridge bridge_;
};

}  // namespace owl::core::applog

#endif  // OWL_CORE_APPLOG_APPLOG_H
