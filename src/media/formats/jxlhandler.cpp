// SPDX-License-Identifier: BSD-3-Clause

#include "jxlhandler.h"

#include <jxl/resizable_parallel_runner.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>

namespace owl::media::formats {

JxlHandler::JxlHandler() = default;

JxlHandler::~JxlHandler() {
  if (decoder_) JxlDecoderDestroy(decoder_);
  if (runner_) JxlResizableParallelRunnerDestroy(runner_);
}

bool JxlHandler::canRead(QIODevice* device) {
  if (!device) return false;
  const QByteArray head = device->peek(12);
  // libjxl's bytes.
  const auto* bytes = std::bit_cast<const uint8_t*>(head.constData());
  const JxlSignature signature =
      JxlSignatureCheck(bytes, static_cast<size_t>(head.size()));
  return signature == JXL_SIG_CODESTREAM || signature == JXL_SIG_CONTAINER;
}

bool JxlHandler::canRead() const {
  if (decoder_) return !done_ && !failed_;
  if (!canRead(device())) return false;
  setFormat("jxl");
  return true;
}

bool JxlHandler::open() const {
  if (decoder_) return !failed_;
  if (failed_ || !device()) return false;
  failed_ = true;
  data_ = device()->readAll();
  // libjxl's bytes.
  const auto* bytes = std::bit_cast<const uint8_t*>(data_.constData());
  decoder_ = JxlDecoderCreate(nullptr);
  runner_ = JxlResizableParallelRunnerCreate(nullptr);
  if (!decoder_ || !runner_ ||
      JxlDecoderSetParallelRunner(decoder_, JxlResizableParallelRunner,
                                  runner_) != JXL_DEC_SUCCESS ||
      JxlDecoderSubscribeEvents(
          decoder_, JXL_DEC_BASIC_INFO | JXL_DEC_FRAME | JXL_DEC_FULL_IMAGE) !=
          JXL_DEC_SUCCESS ||
      JxlDecoderSetInput(decoder_, bytes, static_cast<size_t>(data_.size())) !=
          JXL_DEC_SUCCESS) {
    return false;
  }
  JxlDecoderCloseInput(decoder_);
  // The header first: the size and whether it moves.
  if (JxlDecoderProcessInput(decoder_) != JXL_DEC_BASIC_INFO ||
      JxlDecoderGetBasicInfo(decoder_, &info_) != JXL_DEC_SUCCESS) {
    return false;
  }
  // Two threads at most, as the AVIF decoder: thumbnails decode in parallel.
  JxlResizableParallelRunnerSetThreads(
      runner_, std::min<uint32_t>(2, JxlResizableParallelRunnerSuggestThreads(
                                         info_.xsize, info_.ysize)));
  failed_ = false;
  return true;
}

QSize JxlHandler::shownSize() const {
  // Orientations 5 to 8 turn the picture a quarter.
  return info_.orientation > JXL_ORIENT_FLIP_VERTICAL
             ? QSize(static_cast<int>(info_.ysize),
                     static_cast<int>(info_.xsize))
             : QSize(static_cast<int>(info_.xsize),
                     static_cast<int>(info_.ysize));
}

bool JxlHandler::decodeFrame(QImage* image) {
  if (!open() || done_) return false;
  QImage frame;
  const JxlPixelFormat format{4, JXL_TYPE_UINT8, JXL_NATIVE_ENDIAN, 0};
  for (;;) {
    switch (JxlDecoderProcessInput(decoder_)) {
      case JXL_DEC_FRAME: {
        JxlFrameHeader header{};
        if (JxlDecoderGetFrameHeader(decoder_, &header) == JXL_DEC_SUCCESS &&
            info_.have_animation && info_.animation.tps_numerator > 0) {
          delay_ms_ = static_cast<int>(static_cast<uint64_t>(header.duration) *
                                       1000 * info_.animation.tps_denominator /
                                       info_.animation.tps_numerator);
        }
        break;
      }
      case JXL_DEC_NEED_IMAGE_OUT_BUFFER: {
        const QSize size = shownSize();
        frame = QImage(size, QImage::Format_RGBA8888);
        size_t needed = 0;
        if (frame.isNull() ||
            JxlDecoderImageOutBufferSize(decoder_, &format, &needed) !=
                JXL_DEC_SUCCESS ||
            needed > static_cast<size_t>(frame.sizeInBytes()) ||
            JxlDecoderSetImageOutBuffer(decoder_, &format, frame.bits(),
                                        needed) != JXL_DEC_SUCCESS) {
          failed_ = true;
          return false;
        }
        break;
      }
      case JXL_DEC_FULL_IMAGE:
        ++current_;
        *image = frame;
        return true;
      case JXL_DEC_SUCCESS:
        done_ = true;
        return false;
      default:  // An error, or a file cut short.
        failed_ = true;
        return false;
    }
  }
}

bool JxlHandler::read(QImage* image) { return decodeFrame(image); }

QVariant JxlHandler::option(ImageOption option) const {
  if (!open()) return QVariant();
  switch (option) {
    case Size:
      return shownSize();
    case Animation:
      return static_cast<bool>(info_.have_animation);
    default:
      return QVariant();
  }
}

bool JxlHandler::supportsOption(ImageOption option) const {
  return option == Size || option == Animation;
}

int JxlHandler::imageCount() const {
  // An animation's frame count isn't in the header: unknown (0) until the
  // end; QMovie reads on while canRead() says so.
  if (!open()) return 0;
  return info_.have_animation ? 0 : 1;
}

int JxlHandler::currentImageNumber() const { return current_; }

int JxlHandler::nextImageDelay() const { return delay_ms_; }

int JxlHandler::loopCount() const {
  if (!open() || !info_.have_animation) return 0;
  // num_loops plays in all, 0 for forever; Qt counts the repeats.
  return info_.animation.num_loops == 0
             ? -1
             : static_cast<int>(info_.animation.num_loops) - 1;
}

bool JxlHandler::jumpToNextImage() {
  QImage skipped;
  return decodeFrame(&skipped);
}

QImageIOPlugin::Capabilities JxlPlugin::capabilities(
    QIODevice* device, const QByteArray& format) const {
  if (format == "jxl") return CanRead;
  if (!format.isEmpty()) return {};
  return device && device->isReadable() && JxlHandler::canRead(device)
             ? CanRead
             : Capabilities();
}

QImageIOHandler* JxlPlugin::create(QIODevice* device,
                                   const QByteArray& format) const {
  auto* handler = new JxlHandler;
  handler->setDevice(device);
  handler->setFormat(format.isEmpty() ? QByteArray("jxl") : format);
  return handler;
}

}  // namespace owl::media::formats

#include "moc_jxlhandler.cpp"  // IWYU pragma: keep
