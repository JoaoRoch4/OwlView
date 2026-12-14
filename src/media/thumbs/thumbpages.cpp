// SPDX-License-Identifier: BSD-3-Clause

#include "thumbpages.h"

#include <QDirListing>
#include <QFile>
#include <QFileInfo>
#include <QLatin1Char>
#include <QTimeZone>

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

int removeBefore(const QString& dir, const QDateTime& cutoff) {
  int gone = 0;
  for (const QDirListing::DirEntry& entry :
       QDirListing(dir, QDirListing::IteratorFlag::FilesOnly)) {
    const QString name = entry.fileName();
    const bool page = name.endsWith(QStringLiteral(".bmp")) ||
                      name.endsWith(QStringLiteral(".webp")) ||
                      name.endsWith(QStringLiteral(".part"));
    if (page && entry.lastModified(QTimeZone::UTC) < cutoff &&
        QFile::remove(entry.filePath())) {
      ++gone;
    }
  }
  return gone;
}

}  // namespace owl::media::thumbs::thumbpages
