// SPDX-License-Identifier: BSD-3-Clause

#include "thumbpages.h"

#include <QFile>
#include <QFileInfo>
#include <QLatin1Char>

namespace owl::media::thumbs::thumbpages {

QString path(const QString& dir, const QString& key, int level, bool webp) {
  return dir + QLatin1Char('/') + key + QLatin1Char('-') +
         QString::number(level) +
         (webp ? QStringLiteral(".webp") : QStringLiteral(".bmp"));
}

QString find(const QString& dir, const QString& key, int level,
             bool prefer_webp) {
  for (const bool webp : {prefer_webp, !prefer_webp}) {
    QString page = path(dir, key, level, webp);
    if (QFileInfo::exists(page)) return page;
  }
  return {};
}

bool write(const QString& path, const QByteArray& bytes) {
  if (bytes.isEmpty()) return false;
  const QString part = path + QStringLiteral(".part");
  QFile file(part);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
      file.write(bytes) != bytes.size()) {
    file.remove();
    return false;
  }
  file.close();
  QFile::remove(path);
  return QFile::rename(part, path);
}

}  // namespace owl::media::thumbs::thumbpages
