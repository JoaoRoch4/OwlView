// SPDX-License-Identifier: BSD-3-Clause

#include "heifhandler.h"

#include <QJniEnvironment>
#include <QJniObject>
#include <algorithm>
#include <array>
#include <bit>
#include <string_view>

#include "addresses.h"

namespace owl::media::formats {

namespace {

/** android/src/com/example/qtmediaplayer/HeifDecoder.kt. */
constexpr char kDecoder[] = OWL_JNI_CLASS("HeifDecoder");

/**
 * The HEVC brands of an ISO BMFF file, in order for binary_search. Not mif1:
 * AVIF's too.
 */
constexpr std::array<std::string_view, 8> kHevcBrands{
    "heic", "heim", "heis", "heix", "hevc", "hevm", "hevs", "hevx"};
static_assert(std::ranges::is_sorted(kHevcBrands));

/** The extensions claimed (heif.json's keys). */
bool isHeifFormat(const QByteArray& format) {
  const QByteArray lower = format.toLower();
  return lower == "heic" || lower == "heif" || lower == "hif";
}

/** bytes as a Java byte[] (a local reference the caller deletes). */
jbyteArray toJava(JNIEnv* env, const QByteArray& bytes) {
  jbyteArray array = env->NewByteArray(static_cast<jsize>(bytes.size()));
  if (array) {
    // JNI's jbyte*.
    const auto* source = std::bit_cast<const jbyte*>(bytes.constData());
    env->SetByteArrayRegion(array, 0, static_cast<jsize>(bytes.size()), source);
  }
  return array;
}

}  // namespace

bool HeifHandler::canRead(QIODevice* device) {
  if (!device) return false;
  // An ISO BMFF file: its size, "ftyp", then the major brand. Only the HEVC
  // brands: mif1 is AVIF's too, so a .heic named file is claimed by its
  // extension instead.
  const QByteArray head = device->peek(12);
  if (head.size() < 12 || head.mid(4, 4) != "ftyp") return false;
  return std::ranges::binary_search(kHevcBrands,
                                    std::string_view(head.constData() + 8, 4));
}

bool HeifHandler::canRead() const {
  if (read_) return false;  // One picture per file.
  if (!format().isEmpty() || canRead(device())) {
    if (format().isEmpty()) setFormat("heic");
    return true;
  }
  return false;
}

const QByteArray& HeifHandler::data() const {
  if (!data_read_ && device()) data_ = device()->readAll();
  data_read_ = true;
  return data_;
}

bool HeifHandler::read(QImage* image) {
  if (read_ || data().isEmpty()) return false;
  read_ = true;
  QJniEnvironment env;
  jbyteArray bytes = toJava(env.jniEnv(), data());
  jintArray size_out = env->NewIntArray(2);
  if (!bytes || !size_out) return false;
  const QJniObject pixels = QJniObject::callStaticObjectMethod(
      kDecoder, "decode", "([BII[I)[B", bytes,
      static_cast<jint>(scaled_size_.width()),
      static_cast<jint>(scaled_size_.height()), size_out);
  jint size[2] = {0, 0};
  env->GetIntArrayRegion(size_out, 0, 2, size);
  env->DeleteLocalRef(bytes);
  env->DeleteLocalRef(size_out);
  if (env.checkAndClearExceptions() || !pixels.isValid() || size[0] <= 0 ||
      size[1] <= 0) {
    return false;
  }
  QImage result(size[0], size[1], QImage::Format_RGBA8888);
  const auto array = pixels.object<jbyteArray>();
  const jsize length = env->GetArrayLength(array);
  if (result.isNull() || static_cast<qsizetype>(length) !=
                             static_cast<qsizetype>(size[0]) * size[1] * 4) {
    return false;
  }
  // Rows packed in both: QImage's RGBA8888 lines are 4-byte aligned already.
  // JNI's jbyte*.
  auto* const dest = std::bit_cast<jbyte*>(result.bits());
  env->GetByteArrayRegion(array, 0, length, dest);
  *image = result;
  return true;
}

QVariant HeifHandler::option(ImageOption option) const {
  if (option != Size) return QVariant();
  if (size_.isEmpty() && !data().isEmpty()) {
    QJniEnvironment env;
    jbyteArray bytes = toJava(env.jniEnv(), data());
    if (!bytes) return QVariant();
    const QJniObject found =
        QJniObject::callStaticObjectMethod(kDecoder, "size", "([B)[I", bytes);
    env->DeleteLocalRef(bytes);
    if (env.checkAndClearExceptions() || !found.isValid()) return QVariant();
    jint size[2] = {0, 0};
    env->GetIntArrayRegion(found.object<jintArray>(), 0, 2, size);
    size_ = QSize(size[0], size[1]);
  }
  return size_.isEmpty() ? QVariant() : QVariant(size_);
}

void HeifHandler::setOption(ImageOption option, const QVariant& value) {
  if (option == ScaledSize) scaled_size_ = value.toSize();
}

bool HeifHandler::supportsOption(ImageOption option) const {
  return option == Size || option == ScaledSize;
}

QImageIOPlugin::Capabilities HeifPlugin::capabilities(
    QIODevice* device, const QByteArray& format) const {
  if (isHeifFormat(format)) return CanRead;
  if (!format.isEmpty()) return {};
  return device && device->isReadable() && HeifHandler::canRead(device)
             ? CanRead
             : Capabilities();
}

QImageIOHandler* HeifPlugin::create(QIODevice* device,
                                    const QByteArray& format) const {
  auto* handler = new HeifHandler;
  handler->setDevice(device);
  handler->setFormat(format);
  return handler;
}

}  // namespace owl::media::formats

#include "moc_heifhandler.cpp"  // IWYU pragma: keep
