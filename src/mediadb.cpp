// SPDX-License-Identifier: BSD-3-Clause

#include "mediadb.h"

#include <sqlite3.h>

#include <QStandardPaths>

namespace {

MediaDb* current = nullptr;

}  // namespace

MediaDb::MediaDb(const QString& path) {
  Q_UNUSED(path)
  current = this;
}

MediaDb::~MediaDb() {
  if (current == this) current = nullptr;
}

MediaDb* MediaDb::instance() { return current; }

QString MediaDb::defaultPath() {
  return QStandardPaths::writableLocation(
             QStandardPaths::AppLocalDataLocation) +
         QLatin1String("/media.db");
}

bool MediaDb::isOpen() const { return db_ != nullptr; }

std::optional<FileFacts> MediaDb::file(const QString& path) const {
  Q_UNUSED(path)
  return std::nullopt;
}

void MediaDb::putFiles(const QList<KeptFile>& files) { Q_UNUSED(files) }
