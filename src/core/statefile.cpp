// SPDX-License-Identifier: BSD-3-Clause

#include "statefile.h"

#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSaveFile>
#include <QStandardPaths>
#include <utility>

#include "threadpriority.h"

namespace owl::core {

namespace {

/** Changes this close together are written once. */
constexpr int kWriteDelayMs = 1000;

QString pathIn(QStandardPaths::StandardLocation location, const QString& name) {
  const QString path =
      QStandardPaths::writableLocation(location) + QLatin1Char('/') + name;
  QDir().mkpath(QFileInfo(path).absolutePath());
  return path;
}

}  // namespace

StateFile::StateFile(const QString& name,
                     QStandardPaths::StandardLocation location, QObject* parent)
    : QObject(parent), path_(pathIn(location, name)) {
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

bool StateFile::exists() const { return QFile::exists(path_); }

QByteArray StateFile::load() const {
  QFile file(path_);
  if (!file.open(QIODevice::ReadOnly)) return QByteArray();
  return file.readAll();
}

void StateFile::setSnapshot(std::function<Serializer()> snapshot) {
  snapshot_ = std::move(snapshot);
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
    qWarning("state: %s was unreadable, kept as %s", qPrintable(path_),
             qPrintable(aside));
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
  pool_.start([path = path_, serialize = std::move(serialize), snapshot_ms,
               owner_only = private_] {
    lowerThisThread();  // This file's own pool: only its writes run there.
    QElapsedTimer clock;
    clock.start();
    const QByteArray json = serialize();
    QSaveFile file(path);
    // A private file is never readable by others, not even half written:
    // the temporary one gets the permissions before anything goes in it.
    if (!file.open(QIODevice::WriteOnly) ||
        (owner_only &&
         !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)) ||
        file.write(json) != json.size() || !file.commit()) {
      qWarning("state: couldn't write %s", qPrintable(path));
      return;
    }
    qInfo("state: %s, %lld KB (snapshot %lld ms, written %lld ms, off the GUI)",
          qPrintable(QDir(path).dirName()),
          static_cast<qint64>(json.size() / 1024), snapshot_ms,
          clock.elapsed());
  });
}

void StateFile::setPrivate(bool owner_only) { private_ = owner_only; }

}  // namespace owl::core

#include "moc_statefile.cpp"  // IWYU pragma: keep
