// SPDX-License-Identifier: BSD-3-Clause

#include "thumbnailer.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QDir>
#include <QMetaObject>
#include <QStandardPaths>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QFile>
#include <QIODevice>
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace {

struct Result {
  QString file;  // Empty: no picture.
  qint64 duration_ms = -1;
};

QString thumbnailDir() {
  return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) +
         QStringLiteral("/thumbnails");
}

#ifdef Q_OS_ANDROID

constexpr jint kWidth = 320;
constexpr jint kHeight = 180;
// android.media.MediaMetadataRetriever.METADATA_KEY_DURATION and
// OPTION_CLOSEST_SYNC.
constexpr jint kKeyDuration = 9;
constexpr jint kOptionClosestSync = 2;
constexpr jint kJpegQuality = 80;

QJniObject javaString(const QString& text) {
  return QJniObject::fromString(text);
}

// Writes the frame a tenth of the way in (10 s at most) to file, or else the
// embedded cover art; reads the duration on the way.
Result retrieve(const QUrl& source, const QString& file) {
  QJniEnvironment env;
  Result result;
  QJniObject retriever("android/media/MediaMetadataRetriever");
  if (!retriever.isValid()) return result;

  const QJniObject location = javaString(source.toString(QUrl::FullyEncoded));
  if (source.scheme() == QLatin1String("http") ||
      source.scheme() == QLatin1String("https")) {
    const QJniObject headers("java/util/HashMap");
    retriever.callMethod<void>("setDataSource",
                               "(Ljava/lang/String;Ljava/util/Map;)V",
                               location.object<jstring>(), headers.object());
  } else {
    const QJniObject uri = QJniObject::callStaticObjectMethod(
        "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
        location.object<jstring>());
    retriever.callMethod<void>(
        "setDataSource", "(Landroid/content/Context;Landroid/net/Uri;)V",
        QNativeInterface::QAndroidApplication::context().object(),
        uri.object());
  }
  if (env.checkAndClearExceptions()) {
    retriever.callMethod<void>("release");
    env.checkAndClearExceptions();
    return result;
  }

  const QJniObject duration = retriever.callObjectMethod(
      "extractMetadata", "(I)Ljava/lang/String;", kKeyDuration);
  if (!env.checkAndClearExceptions() && duration.isValid()) {
    bool ok = false;
    const qint64 ms = duration.toString().toLongLong(&ok);
    if (ok && ms > 0) result.duration_ms = ms;
  }

  const qint64 at_ms =
      result.duration_ms > 0 ? qMin<qint64>(result.duration_ms / 10, 10000) : 0;
  QJniObject bitmap = retriever.callObjectMethod(
      "getScaledFrameAtTime", "(JIII)Landroid/graphics/Bitmap;",
      jlong(at_ms * 1000), kOptionClosestSync, kWidth, kHeight);
  if (env.checkAndClearExceptions()) bitmap = QJniObject();

  if (bitmap.isValid()) {
    QJniObject out("java/io/FileOutputStream", "(Ljava/lang/String;)V",
                   javaString(file).object<jstring>());
    if (!env.checkAndClearExceptions() && out.isValid()) {
      const QJniObject jpeg = QJniObject::getStaticObjectField(
          "android/graphics/Bitmap$CompressFormat", "JPEG",
          "Landroid/graphics/Bitmap$CompressFormat;");
      const jboolean written = bitmap.callMethod<jboolean>(
          "compress",
          "(Landroid/graphics/Bitmap$CompressFormat;ILjava/io/OutputStream;)Z",
          jpeg.object(), kJpegQuality, out.object());
      out.callMethod<void>("close");
      if (!env.checkAndClearExceptions() && written) result.file = file;
    }
    bitmap.callMethod<void>("recycle");
  } else {
    const QJniObject art =
        retriever.callObjectMethod("getEmbeddedPicture", "()[B");
    if (!env.checkAndClearExceptions() && art.isValid()) {
      const auto array = art.object<jbyteArray>();
      const jsize size = env->GetArrayLength(array);
      QByteArray bytes(size, Qt::Uninitialized);
      env->GetByteArrayRegion(array, 0, size,
                              reinterpret_cast<jbyte*>(bytes.data()));
      QFile picture(file);
      if (picture.open(QIODevice::WriteOnly) && picture.write(bytes) == size) {
        result.file = file;
      }
    }
  }
  retriever.callMethod<void>("release");
  env.checkAndClearExceptions();
  return result;
}

#endif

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
  const QByteArray hash = QCryptographicHash::hash(
      source.toString(QUrl::FullyEncoded).toUtf8(), QCryptographicHash::Sha1);
  return thumbnailDir() + QLatin1Char('/') + QString::fromLatin1(hash.toHex()) +
         QStringLiteral(".jpg");
}

void Thumbnailer::request(const QUrl& source) {
  const QString file = fileFor(source);
  pool_.start([this, source, file] {
    Result result;
#ifdef Q_OS_ANDROID
    result = retrieve(source, file);
#else
    Q_UNUSED(file)
#endif
    QMetaObject::invokeMethod(
        this,
        [this, source, result] {
          emit ready(source, result.file, result.duration_ms);
        },
        Qt::QueuedConnection);
  });
}
