// SPDX-License-Identifier: BSD-3-Clause

#include "avifhandler.h"

#include <avif/avif.h>

#include <QSize>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace owl::media::formats {

AvifHandler::AvifHandler() = default;

AvifHandler::~AvifHandler() {
  if (decoder_) avifDecoderDestroy(decoder_);
}

bool AvifHandler::canRead(QIODevice* device) {
  if (!device) return false;
  // An ISO BMFF file: its size, "ftyp", then the brand.
  const QByteArray head = device->peek(12);
  if (head.size() < 12 || head.mid(4, 4) != "ftyp") return false;
  const QByteArray brand = head.mid(8, 4);
  return brand == "avif" || brand == "avis";
}

bool AvifHandler::canRead() const {
  if (decoder_) return current_ + 1 < decoder_->imageCount;
  if (!canRead(device())) return false;
  setFormat("avif");
  return true;
}

bool AvifHandler::open() const {
  if (decoder_) return true;
  if (failed_ || !device()) return false;
  data_ = device()->readAll();
  decoder_ = avifDecoderCreate();
  failed_ = true;
  if (!decoder_) return false;
  decoder_->maxThreads = 2;
  // Files from phones and the web bend the rules now and then.
  decoder_->strictFlags = AVIF_STRICT_DISABLED;
  // libavif takes the bytes as uint8_t.
  const auto* bytes = std::bit_cast<const uint8_t*>(data_.constData());
  if (avifDecoderSetIOMemory(decoder_, bytes,
                             static_cast<size_t>(data_.size())) !=
          AVIF_RESULT_OK ||
      avifDecoderParse(decoder_) != AVIF_RESULT_OK) {
    avifDecoderDestroy(decoder_);
    decoder_ = nullptr;
    return false;
  }
  failed_ = false;
  return true;
}

bool AvifHandler::read(QImage* image) {
  if (!open() || avifDecoderNextImage(decoder_) != AVIF_RESULT_OK) {
    return false;
  }
  ++current_;
  const avifImage* frame = decoder_->image;
  QImage result(static_cast<int>(frame->width), static_cast<int>(frame->height),
                QImage::Format_RGBA8888);
  if (result.isNull()) return false;
  avifRGBImage rgb;
  avifRGBImageSetDefaults(&rgb, frame);
  rgb.format = AVIF_RGB_FORMAT_RGBA;
  rgb.depth = 8;
  rgb.pixels = result.bits();
  rgb.rowBytes = static_cast<uint32_t>(result.bytesPerLine());
  if (avifImageYUVToRGB(frame, &rgb) != AVIF_RESULT_OK) return false;
  *image = result;
  return true;
}

QVariant AvifHandler::option(ImageOption option) const {
  if (!open()) return QVariant();
  switch (option) {
    case Size:
      return QSize(static_cast<int>(decoder_->image->width),
                   static_cast<int>(decoder_->image->height));
    case Animation:
      return decoder_->imageCount > 1;
    default:
      return QVariant();
  }
}

bool AvifHandler::supportsOption(ImageOption option) const {
  return option == Size || option == Animation;
}

int AvifHandler::imageCount() const {
  return open() ? decoder_->imageCount : 0;
}

int AvifHandler::currentImageNumber() const { return current_; }

int AvifHandler::nextImageDelay() const {
  if (!decoder_) return 0;
  return static_cast<int>(std::lround(decoder_->imageTiming.duration * 1000));
}

int AvifHandler::loopCount() const {
  if (!open() || decoder_->imageCount < 2) return 0;
  // AVIF_REPETITION_COUNT_INFINITE, or unknown: forever.
  return decoder_->repetitionCount < 0 ? -1 : decoder_->repetitionCount;
}

bool AvifHandler::jumpToNextImage() {
  if (!open() || avifDecoderNextImage(decoder_) != AVIF_RESULT_OK) {
    return false;
  }
  ++current_;
  return true;
}

QImageIOPlugin::Capabilities AvifPlugin::capabilities(
    QIODevice* device, const QByteArray& format) const {
  if (format == "avif" || format == "avifs") return CanRead;
  if (!format.isEmpty()) return {};
  return device && device->isReadable() && AvifHandler::canRead(device)
             ? CanRead
             : Capabilities();
}

QImageIOHandler* AvifPlugin::create(QIODevice* device,
                                    const QByteArray& format) const {
  auto* handler = new AvifHandler;
  handler->setDevice(device);
  handler->setFormat(format.isEmpty() ? QByteArray("avif") : format);
  return handler;
}

}  // namespace owl::media::formats

#include "moc_avifhandler.cpp"  // IWYU pragma: keep
