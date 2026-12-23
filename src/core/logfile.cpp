// SPDX-License-Identifier: BSD-3-Clause

#include "logfile.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QStringList>
#include <QTextStream>
#include <atomic>

#include "pathaddresses.h"
#include "threadsafety.h"

namespace owl::core::logfile {

namespace {

/**
 * This run's file. Written on the log's own thread (AppLog's LogThread),
 * never the GUI's, since 2026-12-14 (the user: "Cria uma thread de log que
 * so e chamado quando o log for ligado"): the file no longer has a thread of
 * its own. Unbuffered: each line goes to the system at once (no fsync), so
 * a crash keeps it and nothing waits for a flush at the end.
 */
class Writer {
 public:
  explicit Writer(const QString& file_path) : path_(file_path) {
    const owl::core::MutexLocker lock(&mutex_);
    file_.setFileName(path_);
  }

  bool open() {
    const owl::core::MutexLocker lock(&mutex_);
    return file_.open(QIODevice::WriteOnly | QIODevice::Append |
                      QIODevice::Text | QIODevice::Unbuffered);
  }

  void add(const QString& line) {
    const QByteArray bytes = line.toUtf8() + '\n';
    const owl::core::MutexLocker lock(&mutex_);
    file_.write(bytes);
  }

  const QString& path() const { return path_; }

 private:
  QString path_;
  owl::core::Mutex mutex_;
  QFile file_ OWL_GUARDED_BY(mutex_);
};

std::atomic<bool> installed{false};
/**
 * Made once and never destroyed: the log's thread delivers its last lines
 * while static objects are torn down.
 */
std::atomic<Writer*> live{nullptr};

}  // namespace

QString severity(owl::log::Level level) {
  switch (level) {
    case owl::log::Level::kTrace:
      return QStringLiteral("TRACE");
    case owl::log::Level::kDebug:
      return QStringLiteral("DEBUG");
    case owl::log::Level::kInfo:
      return QStringLiteral("INFO");
    case owl::log::Level::kWarning:
      return QStringLiteral("WARN");
    case owl::log::Level::kError:
      return QStringLiteral("ERROR");
  }
  return QStringLiteral("?");
}

QString format(const owl::external::qt::log::Record& record) {
  QString line = record.time.toString(QStringLiteral("HH:mm:ss.zzz")) +
                 QStringLiteral(" [") + severity(record.level) +
                 QStringLiteral("] ");
  if (!record.category.isEmpty()) {
    line += record.category + QStringLiteral(": ");
  }
  QString text = record.message;
  text.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
  line += text;
  return line;
}

void write(const owl::external::qt::log::Record& record) {
  if (Writer* to = live.load()) to->add(format(record));
}

QString fileName(const QDateTime& start) {
  return QStringLiteral("app-") +
         start.toString(QStringLiteral("yyyyMMdd-HHmmss")) +
         QStringLiteral(".log");
}

void prune(const QString& folder, int keep) {
  QDir dir(folder);
  // Named by their start: the name's order is their age.
  QStringList runs =
      dir.entryList({QStringLiteral("app-*.log")}, QDir::Files, QDir::Name);
  while (runs.size() > qMax(0, keep)) dir.remove(runs.takeFirst());
}

bool install(const QString& folder, int keep) {
  if (installed.exchange(true)) return false;
  if (!QDir().mkpath(folder)) return false;
  const QDateTime start = QDateTime::currentDateTime();
  // This run among the kept ones.
  prune(folder, keep - 1);
  auto* writer = new Writer(
      QDir(folder).filePath(fileName(start)));  // NOLINT: lives to the end
  if (!writer->open()) {
    delete writer;  // NOLINT
    return false;
  }
  // The run's first line, before any other can come.
  // With the app's name and version (main.cpp sets them first), so a log
  // says which build wrote it.
  // The name the user sees: the display name, which falls back to the
  // application name.
  const QString name = QGuiApplication::applicationDisplayName();
  const QString version = QCoreApplication::applicationVersion();
  const QString app =
      version.isEmpty() ? name : QStringLiteral("%1 %2").arg(name, version);
  writer->add(format(owl::external::qt::log::Record{
      .level = owl::log::Level::kInfo,
      .message =
          QStringLiteral("%1, this run's log, %2").arg(app, writer->path()),
      .category = QStringLiteral("owl.log"),
      .where = {},
      .time = start}));
  live.store(writer);
  return true;
}

QString defaultFolder() {
  const QStringList places =
      QStandardPaths::standardLocations(QStandardPaths::AppDataLocation);
  // On Android, the app-specific external folder is among them.
  for (const QString& place : places) {
    if (place.contains(QStringLiteral(OWL_ANDROID_APP_DATA))) {
      return place + QStringLiteral("/logs");
    }
  }
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
         QStringLiteral("/logs");
}

QString path() {
  const Writer* to = live.load();
  return to != nullptr ? to->path() : QString();
}

void flush() {
  // Unbuffered: each line is with the system once written. What may still
  // be on its way is in the log's thread (AppLog::flush()).
}

}  // namespace owl::core::logfile
