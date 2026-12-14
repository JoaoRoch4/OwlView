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
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

#include "addresses.h"

namespace owl::core::logfile {

namespace {

/** The lines on their way to the file, and the thread that writes them. */
class Writer {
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
/** Stops the writer at exit, after the last line it can still take. */
struct Closer {
  ~Closer() {
    live.store(nullptr);
    if (writer) writer->stop();
  }
};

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
  writer = std::make_unique<Writer>(QDir(folder).filePath(fileName(start)));
  if (!writer->open()) {
    writer.reset();
    return false;
  }
  static Closer closer;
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
  live.store(writer.get());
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

}  // namespace owl::core::logfile
