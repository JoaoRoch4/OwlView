// SPDX-License-Identifier: BSD-3-Clause

#ifndef RAWHANDLER_H
#define RAWHANDLER_H

#include <QByteArray>
#include <QIODevice>
#include <QImage>
#include <QImageIOHandler>
#include <QImageIOPlugin>
#include <QSize>
#include <QVariant>
#include <memory>

class LibRaw;

namespace owl::media::formats {

/**
 * Cameras' RAW photos (DNG, CR2, CR3, NEF, ARW, RAF, ORF, RW2…), for
 * everything in the app that reads pictures through Qt (2026-10-20, the
 * user's request), through LibRaw (vcpkg). Cheap where it can be: the size
 * and the orientation come from the header, and a picture asked at a size the
 * camera's embedded preview covers (thumbnails, the screen, the zoom) is that
 * preview, a JPEG decoded by Qt. Only a picture larger than the preview is
 * developed from the sensor data, always at half size and 8 bits a channel:
 * LibRaw's working buffers for a 24 MP photo at full size are about 192 MB,
 * and ColorOS kills apps in the background past 400 or so.
 */
class RawHandler : public QImageIOHandler {
 public:
  RawHandler();
  ~RawHandler() override;
  RawHandler(const RawHandler&) = delete;
  RawHandler& operator=(const RawHandler&) = delete;

  bool canRead() const override;
  bool read(QImage* image) override;
  QVariant option(ImageOption option) const override;
  void setOption(ImageOption option, const QVariant& value) override;
  bool supportsOption(ImageOption option) const override;

 private:
  /** Opens the file and reads its header once; false if LibRaw can't. */
  bool open() const;
  /** The camera's embedded preview, if it is at least size; else null. */
  QImage preview(const QSize& size) const;
  /** Developed from the sensor data, at half size. */
  QImage develop() const;

  mutable std::unique_ptr<LibRaw> raw_;
  mutable QByteArray
      data_; /**< A device that isn't a local file, read whole. */
  mutable bool failed_ = false;
  QSize scaled_size_;
  bool read_ = false;
};

/**
 * Qt's entry point for the handler: a static plugin linked into the app
 * (main.cpp imports it). It claims files by their extension only: DNG, NEF,
 * CR2 and others are TIFF inside, and Qt's TIFF reader would otherwise show
 * their small first thumbnail.
 */
class RawPlugin : public QImageIOPlugin {
  Q_OBJECT
  Q_PLUGIN_METADATA(IID QImageIOHandlerFactoryInterface_iid FILE "raw.json")

 public:
  Capabilities capabilities(QIODevice* device,
                            const QByteArray& format) const override;
  QImageIOHandler* create(QIODevice* device,
                          const QByteArray& format) const override;
};

}  // namespace owl::media::formats

#endif  // RAWHANDLER_H
