// SPDX-License-Identifier: BSD-3-Clause

#include "framegrabber.h"

#ifdef Q_OS_ANDROID
#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QIODevice>
#include <QJniEnvironment>
#include <bit>

#include "addresses.h"
#include "softframes.h"
#endif

namespace owl::media::thumbs {

#ifdef Q_OS_ANDROID
namespace {

/**
 * android.media.MediaMetadataRetriever.METADATA_KEY_DURATION,
 * METADATA_KEY_VIDEO_WIDTH, _HEIGHT, _ROTATION and OPTION_CLOSEST_SYNC.
 */
constexpr jint kKeyDuration = 9;
constexpr jint kKeyVideoWidth = 18;
constexpr jint kKeyVideoHeight = 19;
constexpr jint kKeyVideoRotation = 24;
constexpr jint kKeyVideoFrameCount = 32; /**< API 28. */
constexpr jint kOptionClosestSync = 2;
constexpr jint kJpegQuality = 80;

/**
 * Whether this phone has a hardware decoder for AV1 (asked once): one that
 * does uses it, as for any other video (the user, 2026-12-23: "para outros
 * celulares, se eles suportarem, é para usar o hardware no AV1"). Also when
 * Android didn't say: the CPU still takes over from a decoder that gives
 * nothing.
 */
bool hardwareTakesAv1() {
  static const bool takes = [] {
    QJniEnvironment env;
    const bool said = QJniObject::callStaticMethod<jboolean>(
        OWL_JNI_CLASS("DeviceInfo"), "decodesInHardware",
        "(Ljava/lang/String;)Z",
        QJniObject::fromString(QStringLiteral("video/av01")).object<jstring>());
    return env.checkAndClearExceptions() || said;
  }();
  return takes;
}

}  // namespace

FrameGrabber::FrameGrabber(const QUrl& source)
    : retriever_("android/media/MediaMetadataRetriever"), source_(source) {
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

QSize FrameGrabber::videoSize() const {
  if (!open_) return QSize();
  QJniEnvironment env;
  const auto number = [this, &env](jint key) {
    const QJniObject value = retriever_.callObjectMethod(
        "extractMetadata", "(I)Ljava/lang/String;", key);
    if (env.checkAndClearExceptions() || !value.isValid()) return 0;
    return value.toString().toInt();
  };
  QSize size(number(kKeyVideoWidth), number(kKeyVideoHeight));
  if ((number(kKeyVideoRotation) / 90) % 2 != 0) size.transpose();
  return size.isEmpty() ? QSize() : size;
}

double FrameGrabber::frameRate() const {
  if (!open_ || duration_ms_ <= 0) return 0;
  QJniEnvironment env;
  const QJniObject value = retriever_.callObjectMethod(
      "extractMetadata", "(I)Ljava/lang/String;", kKeyVideoFrameCount);
  if (env.checkAndClearExceptions() || !value.isValid()) return 0;
  return value.toString().toDouble() * 1000 / static_cast<double>(duration_ms_);
}

QImage FrameGrabber::frame(qint64 at_ms, int max_side) {
  if (!open_) return QImage();
  const QSize room(max_side, max_side);
  if (only_soft_) return soft_->keyFrame(at_ms, room);
  QJniEnvironment env;
  QJniObject bitmap = retriever_.callObjectMethod(
      "getScaledFrameAtTime", "(JIII)Landroid/graphics/Bitmap;",
      static_cast<jlong>(at_ms * 1000), kOptionClosestSync,
      static_cast<jint>(max_side), static_cast<jint>(max_side));
  if (env.checkAndClearExceptions() || !bitmap.isValid()) {
    if (soft() == nullptr) return QImage();
    only_soft_ = soft_->isOpen();
    return soft_->keyFrame(at_ms, room);
  }
  // ARGB_8888 is RGBA in memory, premultiplied; anything else is copied to
  // it first.
  const QJniObject argb = QJniObject::getStaticObjectField(
      "android/graphics/Bitmap$Config", "ARGB_8888",
      "Landroid/graphics/Bitmap$Config;");
  const QJniObject config = bitmap.callObjectMethod(
      "getConfig", "()Landroid/graphics/Bitmap$Config;");
  if (!config.isValid() || !env->IsSameObject(config.object(), argb.object())) {
    QJniObject copy = bitmap.callObjectMethod(
        "copy", "(Landroid/graphics/Bitmap$Config;Z)Landroid/graphics/Bitmap;",
        argb.object(), static_cast<jboolean>(false));
    bitmap.callMethod<void>("recycle");
    if (env.checkAndClearExceptions() || !copy.isValid()) return QImage();
    bitmap = copy;
  }
  QImage image(bitmap.callMethod<jint>("getWidth"),
               bitmap.callMethod<jint>("getHeight"),
               QImage::Format_RGBA8888_Premultiplied);
  if (!image.isNull()) {
    jobject buffer = env->NewDirectByteBuffer(
        image.bits(), static_cast<jlong>(image.sizeInBytes()));
    bitmap.callMethod<void>("copyPixelsToBuffer", "(Ljava/nio/Buffer;)V",
                            buffer);
    env->DeleteLocalRef(buffer);
  }
  bitmap.callMethod<void>("recycle");
  if (env.checkAndClearExceptions()) return QImage();
  return image;
}

QImage FrameGrabber::softFrame(qint64 at_ms, int max_side) {
  if (!source_.isLocalFile()) return QImage();
  SoftFrames frames(source_.toLocalFile(), SoftFrames::Care::kWholeOneCore);
  return frames.keyFrame(at_ms, QSize(max_side, max_side));
}

SoftFrames* FrameGrabber::soft() {
  if (!soft_ && source_.isLocalFile()) {
    soft_ = std::make_unique<SoftFrames>(source_.toLocalFile());
  }
  return soft_.get();
}

QImage FrameGrabber::coverArt() {
  if (!open_) return QImage();
  QJniEnvironment env;
  const QJniObject art =
      retriever_.callObjectMethod("getEmbeddedPicture", "()[B");
  if (env.checkAndClearExceptions() || !art.isValid()) return QImage();
  const auto array = art.object<jbyteArray>();
  const jsize size = env->GetArrayLength(array);
  QByteArray bytes(size, Qt::Uninitialized);
  // JNI's jbyte*.
  auto* const dest = std::bit_cast<jbyte*>(bytes.data());
  env->GetByteArrayRegion(array, 0, size, dest);
  return QImage::fromData(bytes);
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
  const QSize room(width, height);
  // The bubble's and the scenes' pictures of an AV1 video on a phone with no
  // hardware decoder for it: straight to the CPU, on the preview's own thread.
  if (!only_soft_ && !hardwareTakesAv1() && soft() != nullptr) {
    only_soft_ = soft_->isAv1();
  }
  if (only_soft_) return soft_->writeKeyFrame(at_ms, file, room);
  QJniEnvironment env;
  QJniObject bitmap = retriever_.callObjectMethod(
      "getScaledFrameAtTime", "(JIII)Landroid/graphics/Bitmap;",
      static_cast<jlong>(at_ms * 1000), kOptionClosestSync,
      static_cast<jint>(width), static_cast<jint>(height));
  if (env.checkAndClearExceptions() || !bitmap.isValid()) {
    if (soft() == nullptr) return false;
    only_soft_ = soft_->isOpen();
    return soft_->writeKeyFrame(at_ms, file, room);
  }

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
  // JNI's jbyte*.
  auto* const dest = std::bit_cast<jbyte*>(bytes.data());
  env->GetByteArrayRegion(array, 0, size, dest);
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

QImage FrameGrabber::softFrame(qint64 at_ms, int max_side) {
  Q_UNUSED(at_ms)
  Q_UNUSED(max_side)
  return QImage();
}

QSize FrameGrabber::videoSize() const { return QSize(); }

double FrameGrabber::frameRate() const { return 0; }

QImage FrameGrabber::frame(qint64 at_ms, int max_side) {
  Q_UNUSED(at_ms)
  Q_UNUSED(max_side)
  return QImage();
}

QImage FrameGrabber::coverArt() { return QImage(); }

#endif

}  // namespace owl::media::thumbs
