// SPDX-License-Identifier: BSD-3-Clause

#include "thumbnailer.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QDir>
#include <QStandardPaths>

namespace owl::media::thumbs {

namespace {

QString thumbnailDir() {
  static const QString dir = [] {
    const QString path =
        QStandardPaths::writableLocation(QStandardPaths::CacheLocation) +
        QStringLiteral("/thumbnails");
    QDir().mkpath(path);
    return path;
  }();
  return dir;
}

/** The cache files' name: the SHA-1 of the source. */
QString hashOf(const QUrl& source) {
  return QString::fromLatin1(
      QCryptographicHash::hash(source.toString(QUrl::FullyEncoded).toUtf8(),
                               QCryptographicHash::Sha1)
          .toHex());
}

}  // namespace

QString Thumbnailer::seekFileFor(const QUrl& source, qint64 second) {
  return thumbnailDir() + QLatin1Char('/') + hashOf(source) +
         QStringLiteral("-t%1-512.jpg").arg(second);
}

QString Thumbnailer::sceneFileFor(const QUrl& source, int scene) {
  return thumbnailDir() + QLatin1Char('/') + hashOf(source) +
         QStringLiteral("-scene%1.jpg").arg(scene);
}

}  // namespace owl::media::thumbs
