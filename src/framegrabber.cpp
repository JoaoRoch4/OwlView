// SPDX-License-Identifier: BSD-3-Clause

#include "framegrabber.h"

#ifdef Q_OS_ANDROID
#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QIODevice>
#include <QJniEnvironment>

namespace {

// android.media.MediaMetadataRetriever.METADATA_KEY_DURATION and
// OPTION_CLOSEST_SYNC.
constexpr jint kKeyDuration = 9;
constexpr jint kOptionClosestSync = 2;
constexpr jint kJpegQuality = 80;

}  // namespace

FrameGrabber::FrameGrabber(const QUrl& source)
    : retriever_("android/media/MediaMetadataRetriever") {
  QJniEnvironment env;
  if (!retriever_.isValid()) return;
  const QJniObject location =
      QJniObject::fromString(source.toString(QUrl::FullyEncoded));
  if (source.scheme() == QLatin1String("http") ||
      source.scheme() == QLatin1String("https")) {
    const QJniObject headers("java/util/HashMap");
    retriever_.callMethod<void>("setDataSource",
                                "(Ljava/lang/String;Ljava/util/Map;)V",
                                location.object<jstring>(), headers.object());
  } else {
    const QJniObject uri = QJniObject::callStaticObjectMethod(
        "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
        location.object<jstring>());
    retriever_.callMethod<void>(
        "setDataSource", "(Landroid/content/Context;Landroid/net/Uri;)V",
        QNativeInterface::QAndroidApplication::context().object(),
        uri.object());
  }
  if (env.checkAndClearExceptions()) return;
  open_ = true;

  const QJniObject duration = retriever_.callObjectMethod(
      "extractMetadata", "(I)Ljava/lang/String;", kKeyDuration);
  if (!env.checkAndClearExceptions() && duration.isValid()) {
    bool ok = false;
    const qint64 ms = duration.toString().toLongLong(&ok);
    if (ok && ms > 0) duration_ms_ = ms;
  }
}

FrameGrabber::~FrameGrabber() {
  if (!retriever_.isValid()) return;
  QJniEnvironment env;
  retriever_.callMethod<void>("release");
  env.checkAndClearExceptions();
}

bool FrameGrabber::writeFrame(qint64 at_ms, const QString& file, int width,
                              int height) {
  if (!open_) return false;
  QJniEnvironment env;
  QJniObject bitmap = retriever_.callObjectMethod(
      "getScaledFrameAtTime", "(JIII)Landroid/graphics/Bitmap;",
      jlong(at_ms * 1000), kOptionClosestSync, jint(width), jint(height));
  if (env.checkAndClearExceptions() || !bitmap.isValid()) return false;

  bool written = false;
  QJniObject out("java/io/FileOutputStream", "(Ljava/lang/String;)V",
                 QJniObject::fromString(file).object<jstring>());
  if (!env.checkAndClearExceptions() && out.isValid()) {
    const QJniObject jpeg = QJniObject::getStaticObjectField(
        "android/graphics/Bitmap$CompressFormat", "JPEG",
        "Landroid/graphics/Bitmap$CompressFormat;");
    written = bitmap.callMethod<jboolean>(
        "compress",
        "(Landroid/graphics/Bitmap$CompressFormat;ILjava/io/OutputStream;)Z",
        jpeg.object(), kJpegQuality, out.object());
    out.callMethod<void>("close");
    written = !env.checkAndClearExceptions() && written;
  }
  bitmap.callMethod<void>("recycle");
  env.checkAndClearExceptions();
  if (!written) QFile::remove(file);  // No half-written picture.
  return written;
}

bool FrameGrabber::writeCoverArt(const QString& file) {
  if (!open_) return false;
  QJniEnvironment env;
  const QJniObject art =
      retriever_.callObjectMethod("getEmbeddedPicture", "()[B");
  if (env.checkAndClearExceptions() || !art.isValid()) return false;
  const auto array = art.object<jbyteArray>();
  const jsize size = env->GetArrayLength(array);
  QByteArray bytes(size, Qt::Uninitialized);
  env->GetByteArrayRegion(array, 0, size,
                          reinterpret_cast<jbyte*>(bytes.data()));
  QFile picture(file);
  return picture.open(QIODevice::WriteOnly) && picture.write(bytes) == size;
}

#else

FrameGrabber::FrameGrabber(const QUrl& source) { Q_UNUSED(source) }

FrameGrabber::~FrameGrabber() = default;

bool FrameGrabber::writeFrame(qint64 at_ms, const QString& file, int width,
                              int height) {
  Q_UNUSED(at_ms)
  Q_UNUSED(file)
  Q_UNUSED(width)
  Q_UNUSED(height)
  return false;
}

bool FrameGrabber::writeCoverArt(const QString& file) {
  Q_UNUSED(file)
  return false;
}

#endif
