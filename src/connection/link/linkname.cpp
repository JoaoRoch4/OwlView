// SPDX-License-Identifier: BSD-3-Clause

#include "linkname.h"

#include <QFileInfo>
#include <QStringList>
#include <QUrlQuery>

namespace owl::connection::link {

QString linkFileName(const QUrl& link) {
  const QUrlQuery query(link);
  for (const QLatin1String key :
       {QLatin1String("download_filename"), QLatin1String("filename")}) {
    if (query.hasQueryItem(key)) {
      // FullyDecoded: "%2F" is a "/" here, so fileName() keeps only the name.
      const QString name =
          QFileInfo(query.queryItemValue(key, QUrl::FullyDecoded)).fileName();
      if (!name.isEmpty()) return name;
    }
  }
  const QStringList segments =
      link.path(QUrl::FullyDecoded).split(u'/', Qt::SkipEmptyParts);
  return segments.isEmpty() ? QString() : segments.last();
}

QString storageSafeName(QString name) {
  for (const QChar refused : QStringView(u"\\/:*?\"<>|")) {
    name.replace(refused, u'_');
  }
  return name;
}

}  // namespace owl::connection::link
