// SPDX-License-Identifier: BSD-3-Clause

#include "logexport.h"

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QString>
#include <expected>

namespace owl::core::logexport {

namespace {

constexpr qint64 kBlock = 65536;

}  // namespace

std::expected<QString, QString> write(const QString& folder, const QString& run,
                                      const QByteArray& system,
                                      const QDateTime& now) {
  const QString path = QDir(folder).filePath(
      QStringLiteral("OwlView-log-%1.txt")
          .arg(now.toString(QStringLiteral("yyyyMMdd-HHmmss"))));
  if (!QDir().mkpath(folder)) return std::unexpected(folder);
  // A whole file or none: a full disk leaves nothing half written.
  QSaveFile out(path);
  if (!out.open(QIODevice::WriteOnly)) {
    return std::unexpected(out.errorString());
  }
  QFile log(run);
  if (!run.isEmpty() && log.open(QIODevice::ReadOnly)) {
    while (!log.atEnd()) out.write(log.read(kBlock));
  } else {
    out.write("(the log is off: this run has no file)\n");
  }
  if (!system.isEmpty()) {
    out.write("\n---- logcat ----\n");
    out.write(system);
  }
  if (!out.commit()) return std::unexpected(out.errorString());
  return path;
}

}  // namespace owl::core::logexport
