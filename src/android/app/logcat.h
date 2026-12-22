// SPDX-License-Identifier: BSD-3-Clause

#ifndef LOGCAT_H
#define LOGCAT_H

#include <owl/external/qt/async/thread.h>
#include <owl/log/level.h>

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <memory>
#include <optional>

namespace owl::android::app {

/**
 * Android's own log of this app, into the app's (the user, 2026-12-22: "faz
 * o log capturar, se possível, o logcat do Android"): a thread reads
 * `logcat --pid=<this one>` while it is on, and each line joins the log
 * under owl.android.logcat, with its level. An app reads its own lines only:
 * the other apps' ask for a permission Android gives to none. Nothing off
 * Android, unless a test names another program.
 */
class Logcat {
 public:
  /** A line of `logcat -v brief`: "W/Tag( 1234): message". */
  struct Line {
    owl::log::Level level = owl::log::Level::kInfo;
    QString tag;
    QString message;
  };

  /** program and arguments replace logcat's (the tests). */
  explicit Logcat(QString program = defaultProgram(),
                  QStringList arguments = {});
  ~Logcat() { stop(); }
  Logcat(const Logcat&) = delete;
  Logcat& operator=(const Logcat&) = delete;

  /**
   * Reads while level (Preferences::logLevel's name) isn't "off", from that
   * level up; another level starts logcat again, from there on.
   */
  void setLevel(const QString& level);
  /** Ends the reading and its process. */
  void stop();
  bool running() const { return thread_ != nullptr; }

  /** A line's parts; none for what isn't one ("--------- beginning of"). */
  static std::optional<Line> parse(QByteArrayView line);
  /**
   * What the app's log and Qt's own message handler sent there: the log has
   * it already (each line reaches both), and one of owl.android.logcat's
   * taken again would come back for ever.
   */
  static bool isQts(const QString& tag);
  /**
   * The last lines Android kept of this app, with their times, for the
   * export; empty off Android. Runs logcat and waits: not on the GUI thread.
   */
  static QByteArray dump();
  /** Android's logcat; empty elsewhere. */
  static QString defaultProgram();

 private:
  QString program_;
  QStringList arguments_;
  QString level_;
  bool read_before_ = false; /**< What logcat kept is in the log already. */
  std::unique_ptr<owl::async::thread<QThread>> thread_;
};

}  // namespace owl::android::app

#endif  // LOGCAT_H
