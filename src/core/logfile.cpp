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
#include <condition_variable>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

#include "addresses.h"
#include "appbase.h"

namespace logfile {

namespace {

/** The lines on their way to the file, and the thread that writes them. */
class Writer : public AppBase {
 public:
  explicit Writer(const QString& file_path) : path_(file_path) {
    file_.setFileName(path_);
  }
  ~Writer() { stop(); }
  Writer(const Writer&) = delete;
  Writer& operator=(const Writer&) = delete;

  bool open() {
    if (!file_.open(QIODevice::WriteOnly | QIODevice::Append |
                    QIODevice::Text)) {
      return false;
    }
    thread_ = std::thread([this] { run(); });
    return true;
  }

  void add(QString line) {
    {
      const std::lock_guard lock(mutex_);
      if (stopping_) return;
      queue_.push_back(std::move(line));
      ++added_;
    }
    wake_.notify_one();
  }

  /** Until every line added so far is written. */
  void flush() {
    std::unique_lock lock(mutex_);
    const quint64 target = added_;
    done_.wait(lock,
               [this, target] { return written_ >= target || stopping_; });
  }

  /** Writes what is left and ends the thread. */
  void stop() {
    {
      const std::lock_guard lock(mutex_);
      if (stopping_) return;
      stopping_ = true;
    }
    wake_.notify_one();
    if (thread_.joinable()) thread_.join();
  }

  const QString& path() const { return path_; }

 private:
  void run() {
    std::unique_lock lock(mutex_);
    while (true) {
      wake_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
      std::deque<QString> batch;
      batch.swap(queue_);
      const bool last = stopping_;
      lock.unlock();
      for (const QString& line : batch) {
        file_.write(line.toUtf8());
        file_.write("\n");
      }
      file_.flush();  // To the system, not fsync: a crash keeps the lines.
      lock.lock();
      written_ += batch.size();
      done_.notify_all();
      if (last && queue_.empty()) break;
    }
  }

  QString path_;
  QFile file_;
  std::thread thread_;
  std::mutex mutex_;
  std::condition_variable wake_;
  std::condition_variable done_;
  std::deque<QString> queue_;
  quint64 added_ = 0;
  quint64 written_ = 0;
  bool stopping_ = false;
};

std::atomic<bool> installed{false};
/** Lives until the program ends; its destructor writes the rest. */
std::unique_ptr<Writer> writer;
std::atomic<Writer*> live{nullptr};
QtMessageHandler earlier = nullptr;

void handler(QtMsgType type, const QMessageLogContext& context,
             const QString& message) {
  if (Writer* to = live.load()) {
    to->add(format(type, context, message, QDateTime::currentDateTime()));
    // The earlier handler aborts on a fatal message: on disk first.
    if (type == QtFatalMsg) to->flush();
  }
  if (earlier != nullptr) earlier(type, context, message);
}

/** Stops the writer at exit, after the last line it can still take. */
struct Closer {
  ~Closer() {
    live.store(nullptr);
    if (writer) writer->stop();
  }
};

}  // namespace

QString severity(QtMsgType type) {
  switch (type) {
    case QtDebugMsg:
      return QStringLiteral("DEBUG");
    case QtInfoMsg:
      return QStringLiteral("INFO");
    case QtWarningMsg:
      return QStringLiteral("WARN");
    case QtCriticalMsg:
      return QStringLiteral("ERROR");
    case QtFatalMsg:
      return QStringLiteral("FATAL");
  }
  return QStringLiteral("?");
}

QString format(QtMsgType type, const QMessageLogContext& context,
               const QString& message, const QDateTime& when) {
  QString line = when.toString(QStringLiteral("HH:mm:ss.zzz")) +
                 QStringLiteral(" [") + severity(type) + QStringLiteral("] ");
  if (context.category != nullptr &&
      std::strcmp(context.category, "default") != 0) {
    line += QLatin1String(context.category) + QStringLiteral(": ");
  }
  QString text = message;
  text.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
  line += text;
  return line;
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
  writer = std::make_unique<Writer>(QDir(folder).filePath(fileName(start)));
  if (!writer->open()) {
    writer.reset();
    return false;
  }
  static Closer closer;
  // The run's first line, before any other can come.
  QMessageLogContext context;
  context.category = "log";
  // With the app's name and version (main.cpp sets them first), so a log
  // says which build wrote it.
  // The name the user sees: the display name, which falls back to the
  // application name.
  const QString name = QGuiApplication::applicationDisplayName();
  const QString version = QCoreApplication::applicationVersion();
  const QString app =
      version.isEmpty() ? name : QStringLiteral("%1 %2").arg(name, version);
  writer->add(
      format(QtInfoMsg, context,
             QStringLiteral("%1, this run's log, %2").arg(app, writer->path()),
             start));
  live.store(writer.get());
  earlier = qInstallMessageHandler(handler);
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
  if (Writer* to = live.load()) to->flush();
}

}  // namespace logfile
