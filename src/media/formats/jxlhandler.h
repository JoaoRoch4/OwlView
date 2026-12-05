// SPDX-License-Identifier: BSD-3-Clause

#ifndef JXLHANDLER_H
#define JXLHANDLER_H

#include <jxl/decode.h>

#include <QByteArray>
#include <QIODevice>
#include <QImage>
#include <QImageIOHandler>
#include <QImageIOPlugin>
#include <QSize>
#include <QVariant>

namespace owl::media::formats {

/**
 * JPEG XL pictures, still or animated, for everything in the app that reads
 * pictures through Qt (2026-10-20, the user's request): Qt Image Formats has
 * no JPEG XL, and Android doesn't decode it either. Decoded by libjxl (vcpkg)
 * on two threads, one frame at a time, turned as the file says.
 */
class JxlHandler : public QImageIOHandler {
 public:
  JxlHandler();
  ~JxlHandler() override;
  JxlHandler(const JxlHandler&) = delete;
  JxlHandler& operator=(const JxlHandler&) = delete;

  /** Whether device holds JPEG XL (a bare codestream or the container). */
  static bool canRead(QIODevice* device);

  bool canRead() const override;
  bool read(QImage* image) override;
  QVariant option(ImageOption option) const override;
  bool supportsOption(ImageOption option) const override;
  int imageCount() const override;
  int currentImageNumber() const override;
  int nextImageDelay() const override;
  int loopCount() const override;
  bool jumpToNextImage() override;

 private:
  /** Reads the device and its header once; false if it isn't JPEG XL. */
  bool open() const;
  /** The next frame into image; false at the end or on an error. */
  bool decodeFrame(QImage* image);
  /** The size as shown: the decoder turns the frames itself. */
  QSize shownSize() const;

  mutable QByteArray data_; /**< libjxl reads from it while decoding. */
  mutable JxlDecoder* decoder_ = nullptr;
  mutable void* runner_ = nullptr;
  mutable JxlBasicInfo info_{};
  mutable bool failed_ = false;
  bool done_ = false;
  int current_ = -1;
  int delay_ms_ = 0;
};

/**
 * Qt's entry point for the handler: a static plugin linked into the app
 * (main.cpp imports it).
 */
class JxlPlugin : public QImageIOPlugin {
  Q_OBJECT
  Q_PLUGIN_METADATA(IID QImageIOHandlerFactoryInterface_iid FILE "jxl.json")

 public:
  Capabilities capabilities(QIODevice* device,
                            const QByteArray& format) const override;
  QImageIOHandler* create(QIODevice* device,
                          const QByteArray& format) const override;
};

}  // namespace owl::media::formats

#endif  // JXLHANDLER_H
