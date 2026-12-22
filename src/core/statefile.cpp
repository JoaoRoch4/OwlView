// SPDX-License-Identifier: BSD-3-Clause

#include "statefile.h"

#include <owl/external/qt/async/thread.h>
#include <owl/serial/serial.h>

#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QStandardPaths>
#include <chrono>
#include <cstddef>
#include <span>
#include <utility>

#include "applogcalls.h"
#include "threadpriority.h"

namespace owl::core {

namespace {

/** Changes this close together are written once (setWriteDelay()). */
constexpr int kWriteDelayMs = 1000;

QString pathIn(QStandardPaths::StandardLocation location, const QString& name) {
  const QString path =
      QStandardPaths::writableLocation(location) + QLatin1Char('/') + name;
  QDir().mkpath(QFileInfo(path).absolutePath());
  return path;
}

/** The `.bin` beside a `.json`: the same path with the other suffix. */
QString binPath(const QString& json_path) {
  static const QString kJson = QStringLiteral(".json");
  return (json_path.endsWith(kJson) ? json_path.chopped(kJson.size())
                                    : json_path) +
         QStringLiteral(".bin");
}

QByteArray readAll(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return QByteArray();
  return file.readAll();
}

}  // namespace

StateFile::StateFile(const QString& name,
                     QStandardPaths::StandardLocation location, QObject* parent)
    : QObject(parent),
      path_(binPath(pathIn(location, name))),
      json_path_(pathIn(location, name)) {
  pool_.setMaxThreadCount(1);
  timer_.setSingleShot(true);
  timer_.setInterval(kWriteDelayMs);
  connect(&timer_, &QTimer::timeout, this, &StateFile::write);
  // Android may kill the app at any time once it leaves the screen.
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
          [this](Qt::ApplicationState state) {
            if (state != Qt::ApplicationActive) flush();
          });
}

// Only running out of memory could throw here, which ends the app anyway.
// NOLINTNEXTLINE(bugprone-exception-escape)
StateFile::~StateFile() { flushAndWait(); }

bool StateFile::exists() const {
  return QFile::exists(path_) || QFile::exists(json_path_);
}

QByteArray StateFile::load() const {
  return readAll(legacy() ? json_path_ : path_);
}

bool StateFile::legacy() const {
  return !QFile::exists(path_) && QFile::exists(json_path_);
}

void StateFile::setSnapshot(std::function<Serializer()> snapshot) {
  snapshot_ = std::move(snapshot);
}

void StateFile::setWriteDelay(std::chrono::milliseconds delay) {
  timer_.setInterval(delay);
}

void StateFile::markDirty() {
  dirty_ = true;
  if (!timer_.isActive()) timer_.start();
}

void StateFile::flush() {
  if (dirty_) write();
}

void StateFile::flushAndWait() {
  flush();
  pool_.waitForDone();
}

void StateFile::setAside() {
  const QString aside = path_ + QStringLiteral(".bad");
  QFile::remove(aside);
  if (QFile::rename(path_, aside)) {
    owl::core::applog::warning(owl::core::applog::kCore,
                               "state: {} was unreadable, kept as {}", path_,
                               aside);
  }
}

void StateFile::write() {
  timer_.stop();
  if (!dirty_ || !snapshot_) return;
  dirty_ = false;
  QElapsedTimer clock;
  clock.start();
  Serializer serialize = snapshot_();
  const qint64 snapshot_ms = clock.elapsed();
  owl::external::qt::async::start(
      pool_, "state write",
      [path = path_, serialize = std::move(serialize), snapshot_ms,
       owner_only = private_] {
        lowerThisThread();  // This file's own pool: only its writes run there.
        QElapsedTimer clock;
        clock.start();
        const QByteArray bytes = serialize();
        // Made in the constructor, and gone since if the thumbnails' sweep
        // found it empty or the user cleared the app's cache.
        QDir().mkpath(QFileInfo(path).absolutePath());
        // A private file is never readable by others, not even half written:
        // writeFile() creates the temporary with the permissions.
        const auto written = owl::serial::writeFile(
            QFile::encodeName(path).toStdString(),
            std::as_bytes(std::span(bytes.constData(),
                                    static_cast<std::size_t>(bytes.size()))),
            owner_only ? owl::serial::Access::kOwnerOnly
                       : owl::serial::Access::kShared);
        if (!written) {
          owl::core::applog::warning(owl::core::applog::kCore,
                                     "state: couldn't write {}: {}", path,
                                     written.error().message.c_str());
          return;
        }
        owl::core::applog::info(
            owl::core::applog::kCore,
            "state: {}, {} KB (snapshot {} ms, written {} ms, off the GUI)",
            QDir(path).dirName(), static_cast<qint64>(bytes.size() / 1024),
            snapshot_ms, clock.elapsed());
      });
}

void StateFile::setPrivate(bool owner_only) { private_ = owner_only; }

}  // namespace owl::core

#include "moc_statefile.cpp"  // IWYU pragma: keep
