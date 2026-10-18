// SPDX-License-Identifier: BSD-3-Clause

#include "thumbnailer.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QImageIOHandler>
#include <QImageReader>
#include <QMetaObject>
#include <QSize>
#include <QStandardPaths>

#include "framegrabber.h"
#include "imagefetch.h"
#include "linkresolver.h"
#include "mediakind.h"
#include "playlistmodel.h"

namespace {

struct Result {
  QString file;  // Empty: no picture.
  qint64 duration_ms = -1;
  double aspect = 0;
};

// The drawers show a frame at its own shape, up to the width of a phone
// (300 dp, 600-odd pixels): the thumbnail fits in this square, uncropped, so
// its size is the media's shape.
constexpr int kThumbnailBox = 640;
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
  QSize size = reader.size();
  // The reader scales before it turns the picture upright.
  if (reader.transformation() & QImageIOHandler::TransformationRotate90) {
    size.transpose();
  }
  // A drawing (SVG) is drawn at the box's size, however small it says it is.
  const bool drawn = isVectorImage(PlaylistModel::nameOf(source));
  if (size.isValid() && (drawn || size.width() > kThumbnailBox ||
                         size.height() > kThumbnailBox)) {
    QSize scaled =
        size.scaled(QSize(kThumbnailBox, kThumbnailBox), Qt::KeepAspectRatio);
    if (reader.transformation() & QImageIOHandler::TransformationRotate90) {
      scaled.transpose();
    }
    reader.setScaledSize(scaled);
  }
  const QImage image = reader.read();
  if (!image.isNull() && image.save(file, "JPEG", kThumbnailQuality)) {
    result.file = file;
    result.aspect = Thumbnailer::aspectOf(file);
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
  if (grabber.writeFrame(at_ms, file, kThumbnailBox, kThumbnailBox) ||
      grabber.writeCoverArt(file)) {
    result.file = file;
    result.aspect = Thumbnailer::aspectOf(file);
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
  // "-640": the size; the 320 × 180 ones of before are made again.
  return thumbnailDir() + QLatin1Char('/') + hashOf(source) +
         QStringLiteral("-640.jpg");
}

double Thumbnailer::aspectOf(const QString& file) {
  // The header only: no decoding.
  const QSize size = QImageReader(file).size();
  return size.isEmpty() ? 0 : double(size.width()) / size.height();
}

QString Thumbnailer::seekFileFor(const QUrl& source, qint64 second) {
  return thumbnailDir() + QLatin1Char('/') + hashOf(source) +
         QStringLiteral("-t%1.jpg").arg(second);
}

QString Thumbnailer::sceneFileFor(const QUrl& source, int scene) {
  return thumbnailDir() + QLatin1Char('/') + hashOf(source) +
         QStringLiteral("-scene%1.jpg").arg(scene);
}

void Thumbnailer::requestImage(const QUrl& source, const QUrl& image) {
  const QString file = fileFor(source);
  pool_.start([this, source, image, file] {
    Result result;
    QImage picture = imagefetch::fetch(image);
    if (picture.width() > kThumbnailBox || picture.height() > kThumbnailBox) {
      picture = picture.scaled(kThumbnailBox, kThumbnailBox,
                               Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    if (!picture.isNull() && picture.convertToFormat(QImage::Format_RGB888)
                                 .save(file, "JPEG", kThumbnailQuality)) {
      result.file = file;
      result.aspect = double(picture.width()) / picture.height();
    }
    QMetaObject::invokeMethod(
        this,
        [this, source, result] {
          emit ready(source, result.file, result.duration_ms, result.aspect);
        },
        Qt::QueuedConnection);
  });
}

void Thumbnailer::request(const QUrl& source) {
  // A page (YouTube…): MediaMetadataRetriever would download its HTML.
  if (LinkResolver::isPage(source)) return;
  const QString file = fileFor(source);
  pool_.start([this, source, file] {
    const bool image =
        mediaKindOf(PlaylistModel::nameOf(source)) == MediaKind::kImage;
    Result result;
    if (QFileInfo::exists(file)) {
      // Made in an earlier run: only the length, without a frame.
      result.file = file;
      result.aspect = aspectOf(file);
      result.duration_ms = image ? 0 : FrameGrabber(source).durationMs();
    } else {
      result = image ? scaleImage(source, file) : retrieve(source, file);
    }
    QMetaObject::invokeMethod(
        this,
        [this, source, result] {
          emit ready(source, result.file, result.duration_ms, result.aspect);
        },
        Qt::QueuedConnection);
  });
}
