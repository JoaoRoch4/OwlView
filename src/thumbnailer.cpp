// SPDX-License-Identifier: BSD-3-Clause

#include "thumbnailer.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QDir>
#include <QImage>
#include <QImageReader>
#include <QMetaObject>
#include <QSize>
#include <QStandardPaths>

#include "framegrabber.h"
#include "linkresolver.h"
#include "mediakind.h"
#include "playlistmodel.h"

namespace {

struct Result {
  QString file;  // Empty: no picture.
  qint64 duration_ms = -1;
};

constexpr int kThumbnailWidth = 320;
constexpr int kThumbnailHeight = 180;
constexpr int kThumbnailQuality = 80;  // JPEG.

QString thumbnailDir() {
  return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) +
         QStringLiteral("/thumbnails");
}

// The cache files' name: the SHA-1 of the source.
QString hashOf(const QUrl& source) {
  return QString::fromLatin1(
      QCryptographicHash::hash(source.toString(QUrl::FullyEncoded).toUtf8(),
                               QCryptographicHash::Sha1)
          .toHex());
}

// A picture's thumbnail: decoded small (JPEG decodes straight at a fraction of
// its size), turned upright as its EXIF tag says. A picture has no length:
// 0, known, so it is not asked again at the next start.
Result scaleImage(const QUrl& source, const QString& file) {
  Result result;
  result.duration_ms = 0;
  QImageReader reader(source.isLocalFile() ? source.toLocalFile()
                                           : source.toString());
  reader.setAutoTransform(true);
  const QSize size = reader.size();
  if (size.isValid()) {
    reader.setScaledSize(size.scaled(QSize(kThumbnailWidth, kThumbnailHeight),
                                     Qt::KeepAspectRatioByExpanding));
  }
  const QImage image = reader.read();
  if (!image.isNull() && image.save(file, "JPEG", kThumbnailQuality)) {
    result.file = file;
  }
  return result;
}

// The opening key frame (a tenth of the way in, 100 ms at most: the user's
// choice), or else the embedded cover art (audio); the duration on the way.
// Android only: elsewhere FrameGrabber opens nothing.
Result retrieve(const QUrl& source, const QString& file) {
  Result result;
  FrameGrabber grabber(source);
  if (!grabber.isOpen()) return result;
  result.duration_ms = grabber.durationMs();
  const qint64 at_ms =
      result.duration_ms > 0 ? qMin<qint64>(result.duration_ms / 10, 100) : 0;
  if (grabber.writeFrame(at_ms, file, kThumbnailWidth, kThumbnailHeight) ||
      grabber.writeCoverArt(file)) {
    result.file = file;
  }
  return result;
}

}  // namespace

Thumbnailer::Thumbnailer(QObject* parent) : QObject(parent) {
  pool_.setMaxThreadCount(1);  // One at a time: links download, files read.
  QDir().mkpath(thumbnailDir());
}

Thumbnailer::~Thumbnailer() {
  pool_.clear();
  pool_.waitForDone();  // No task outlives this object.
}

QString Thumbnailer::fileFor(const QUrl& source) {
  return thumbnailDir() + QLatin1Char('/') + hashOf(source) +
         QStringLiteral(".jpg");
}

QString Thumbnailer::seekFileFor(const QUrl& source, qint64 second) {
  return thumbnailDir() + QLatin1Char('/') + hashOf(source) +
         QStringLiteral("-t%1.jpg").arg(second);
}

QString Thumbnailer::sceneFileFor(const QUrl& source, int scene) {
  return thumbnailDir() + QLatin1Char('/') + hashOf(source) +
         QStringLiteral("-scene%1.jpg").arg(scene);
}

void Thumbnailer::request(const QUrl& source) {
  // A page (YouTube…): MediaMetadataRetriever would download its HTML.
  if (LinkResolver::isPage(source)) return;
  const QString file = fileFor(source);
  pool_.start([this, source, file] {
    Result result;
    result = mediaKindOf(PlaylistModel::nameOf(source)) == MediaKind::kImage
                 ? scaleImage(source, file)
                 : retrieve(source, file);
    QMetaObject::invokeMethod(
        this,
        [this, source, result] {
          emit ready(source, result.file, result.duration_ms);
        },
        Qt::QueuedConnection);
  });
}
