// SPDX-License-Identifier: BSD-3-Clause
#ifndef OWL_CORE_APPLOG_APPLOG_H
#define OWL_CORE_APPLOG_APPLOG_H

#include <owl/external/qt/log/bridge.h>
#include <owl/external/qt/log/fanout.h>
#include <owl/external/qt/log/logger.h>
#include <owl/external/qt/log/logthread.h>
#include <owl/external/qt/log/ring.h>
#include <owl/hdelegate.h>

#include <QString>
#include <QStringList>
#include <atomic>
#include <optional>

#include "ringfeed.h"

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
  /** Who reads the ring as lines come (the log windows' LogModel). */
  [[nodiscard]] RingFeed& feed() { return feed_; }

  /** The level name that switches the log off (setLevelName). */
  static constexpr const char* kOff = "off";

  /**
   * The level by its name ("debug", "info", "warning", "error", as
   * Preferences::logLevel keeps it), which switches the log on; kOff
   * switches it off; an unknown name leaves it. Whether it was taken.
   */
  bool setLevelName(const QString& name);
  /** The level's name, or kOff while the log is off. */
  [[nodiscard]] QString levelName() const;

  /**
   * Switches the log on or off (the command box's `log on|off`): off, the
   * log's thread delivers what it has and ends; the next line after on
   * starts it again.
   */
  void setEnabled(bool on);
  /** Whether the log's thread runs: only after a line, while the log is on. */
  [[nodiscard]] bool threadRunning() const { return thread_.running(); }
  /** What a run's lines start with (setHeader). */
  using Header = owl::HDelegate<QStringList()>;
  /**
   * The lines, in kDevice, that go before the next one logged, whatever the
   * level: header is asked for them once, on the log's thread, so a log that
   * stays off never asks. After logfile::install(), for the file to have
   * them too.
   */
  void setHeader(Header header);
  /**
   * A line of the header's that came later (the GPU's, once it draws):
   * whatever the level, while the log is on.
   */
  void addToHeader(const QString& text);
  /**
   * Until every line logged so far is in the file and the ring (tests, the
   * end of a fatal message). Waits for the log's thread: never on the GUI
   * thread in the app's normal run.
   */
  void flush() { thread_.flush(); }
  /**
   * The program's end: the log's thread delivers the rest and stays off; a
   * line after it is written on the thread that logged it.
   */
  void close() { thread_.close(); }

 private:
  AppLog();
  ~AppLog() = default;

  /** The log's thread's: the header if it is due, then record. */
  void deliver(const qlog::Record& record);

  qlog::Logger logger_;
  qlog::Ring ring_;
  RingFeed feed_{ring_};
  qlog::Fanout<2> fanout_;
  Header header_;
  /** Set after header_, and cleared by the one line that takes it. */
  std::atomic<bool> header_due_{false};
  /**
   * The log's own thread (the user, 2026-12-14: "Cria uma thread de log que
   * so e chamado quando o log for ligado"): a line logged only joins its
   * queue, and the thread hands it to the file and the ring.
   */
  qlog::LogThread thread_;
  qlog::QtBridge bridge_;
};

}  // namespace owl::core::applog

#endif  // OWL_CORE_APPLOG_APPLOG_H
