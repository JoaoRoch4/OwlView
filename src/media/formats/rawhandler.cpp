// SPDX-License-Identifier: BSD-3-Clause

#include "rawhandler.h"

#include <libraw/libraw.h>

#include <QFile>
#include <QFileInfo>
#include <QString>
#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

namespace owl::media::formats {

namespace {

/** The extensions claimed (raw.json's keys), in order for binary_search. */
constexpr std::array<std::string_view, 25> kRawFormats{
    "3fr", "arw", "cr2", "cr3", "crw", "dcr", "dng", "erf", "iiq",
    "kdc", "mef", "mos", "mrw", "nef", "nrw", "orf", "pef", "raf",
    "raw", "rw2", "rwl", "sr2", "srf", "srw", "x3f"};
static_assert(std::ranges::is_sorted(kRawFormats));

bool isRawFormat(const QByteArray& format) {
  const QByteArray lower = format.toLower();
  return std::ranges::binary_search(
      kRawFormats,
      std::string_view(lower.constData(), static_cast<size_t>(lower.size())));
}

/**
 * An image LibRaw made in memory (a preview or a developed picture), as a
 * QImage; null if it isn't one Qt can show. Freed either way.
 */
QImage toImage(libraw_processed_image_t* made) {
  if (!made) return QImage();
  QImage image;
  if (made->type == LIBRAW_IMAGE_JPEG) {
    image =
        QImage::fromData(made->data, static_cast<int>(made->data_size), "JPEG");
  } else if (made->type == LIBRAW_IMAGE_BITMAP && made->bits == 8 &&
             made->colors == 3) {
    // Rows packed, three bytes a pixel: copied out before LibRaw frees it.
    image =
        QImage(made->data, made->width, made->height,
               static_cast<qsizetype>(made->width) * 3, QImage::Format_RGB888)
            .copy();
  }
  LibRaw::dcraw_clear_mem(made);
  return image;
}

bool covers(const QSize& have, const QSize& wanted) {
  return have.width() >= wanted.width() && have.height() >= wanted.height();
}

}  // namespace

RawHandler::RawHandler() = default;

RawHandler::~RawHandler() = default;

bool RawHandler::canRead() const {
  if (read_) return false;  // One picture per file.
  return open();
}

bool RawHandler::open() const {
  if (raw_) return !failed_;
  if (failed_ || !device()) return false;
  failed_ = true;
  // LibRaw's thread-safe build (raw_r): thumbnails decode on two threads.
  raw_ = std::make_unique<LibRaw>();
  int result = LIBRAW_UNSPECIFIED_ERROR;
  // A local file is opened by LibRaw itself, which reads only what it needs;
  // anything else (a content:// document) is read whole.
  const auto* file = qobject_cast<const QFile*>(device());
  const QString path = file ? file->fileName() : QString();
  if (!path.isEmpty() && !path.startsWith(QLatin1String("content:")) &&
      QFileInfo(path).isFile()) {
    result = raw_->open_file(QFile::encodeName(path).constData());
  } else {
    data_ = device()->readAll();
    result =
        raw_->open_buffer(data_.constData(), static_cast<size_t>(data_.size()));
  }
  if (result != LIBRAW_SUCCESS) return false;
  // The picture as stored; Qt turns it (the ImageTransformation option).
  raw_->imgdata.params.user_flip = 0;
  failed_ = false;
  return true;
}

QImage RawHandler::preview(const QSize& size) const {
  const libraw_thumbnail_t& thumb = raw_->imgdata.thumbnail;
  // Not unpacked yet: its size is in the header.
  if (thumb.twidth == 0 || thumb.theight == 0 ||
      !covers(QSize(thumb.twidth, thumb.theight), size) ||
      raw_->unpack_thumb() != LIBRAW_SUCCESS) {
    return QImage();
  }
  int error = 0;
  return toImage(raw_->dcraw_make_mem_thumb(&error));
}

QImage RawHandler::develop() const {
  libraw_output_params_t& params = raw_->imgdata.params;
  params.output_bps = 8;
  params.use_camera_wb = 1;
  // Always at half size: LibRaw holds four 16-bit channels a pixel while it
  // develops, 192 MB for 24 MP at full size, 48 MB at half.
  params.half_size = 1;
  if (raw_->unpack() != LIBRAW_SUCCESS ||
      raw_->dcraw_process() != LIBRAW_SUCCESS) {
    return QImage();
  }
  int error = 0;
  return toImage(raw_->dcraw_make_mem_image(&error));
}

bool RawHandler::read(QImage* image) {
  if (read_ || !open()) return false;
  read_ = true;
  // Without a size asked, half the sensor's is plenty: the preview if it has
  // that much, else developed at half size.
  const QSize full(raw_->imgdata.sizes.width, raw_->imgdata.sizes.height);
  QImage picture = preview(scaled_size_.isEmpty() ? full / 2 : scaled_size_);
  if (picture.isNull()) picture = develop();
  raw_->recycle();  // The sensor data and buffers go at once.
  if (picture.isNull()) return false;
  if (!scaled_size_.isEmpty() && picture.size() != scaled_size_) {
    picture = picture.scaled(scaled_size_, Qt::IgnoreAspectRatio,
                             Qt::SmoothTransformation);
  }
  *image = picture;
  return true;
}

QVariant RawHandler::option(ImageOption option) const {
  if (!open()) return QVariant();
  switch (option) {
    case Size:
      return QSize(raw_->imgdata.sizes.width, raw_->imgdata.sizes.height);
    case ImageTransformation:
      // LibRaw's flip: 3 half a turn, 5 a quarter left, 6 a quarter right.
      switch (raw_->imgdata.sizes.flip) {
        case 3:
          return static_cast<int>(QImageIOHandler::TransformationRotate180);
        case 5:
          return static_cast<int>(QImageIOHandler::TransformationRotate270);
        case 6:
          return static_cast<int>(QImageIOHandler::TransformationRotate90);
        default:
          return static_cast<int>(QImageIOHandler::TransformationNone);
      }
    default:
      return QVariant();
  }
}

void RawHandler::setOption(ImageOption option, const QVariant& value) {
  if (option == ScaledSize) scaled_size_ = value.toSize();
}

bool RawHandler::supportsOption(ImageOption option) const {
  return option == Size || option == ScaledSize ||
         option == ImageTransformation;
}

QImageIOPlugin::Capabilities RawPlugin::capabilities(
    QIODevice* /*device*/, const QByteArray& format) const {
  return isRawFormat(format) ? CanRead : Capabilities();
}

QImageIOHandler* RawPlugin::create(QIODevice* device,
                                   const QByteArray& format) const {
  auto* handler = new RawHandler;
  handler->setDevice(device);
  handler->setFormat(format);
  return handler;
}

}  // namespace owl::media::formats

#include "moc_rawhandler.cpp"  // IWYU pragma: keep
