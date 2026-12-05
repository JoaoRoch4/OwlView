// SPDX-License-Identifier: BSD-3-Clause

#ifndef AVIFHANDLER_H
#define AVIFHANDLER_H

#include <QByteArray>
#include <QIODevice>
#include <QImage>
#include <QImageIOHandler>
#include <QImageIOPlugin>
#include <QVariant>

struct avifDecoder;

namespace owl::media::formats {

/**
 * AVIF pictures, still or animated, for everything in the app that reads
 * pictures through Qt (QML's Image and AnimatedImage, QImageReader in
 * Thumbnailer and PlayerSession): Qt Image Formats has no AVIF. Decoded by
 * libavif (vcpkg) with dav1d, the AV1 decoder of the same family as the
 * phone's own (Android's c2.android.av1-dav1d).
 */
class AvifHandler : public QImageIOHandler {
 public:
  AvifHandler();
  ~AvifHandler() override;
  AvifHandler(const AvifHandler&) = delete;
  AvifHandler& operator=(const AvifHandler&) = delete;

  /** Whether device holds an AVIF file (its ftyp box says avif or avis). */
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
  /** Reads the device and parses it once; false if it isn't AVIF. */
  bool open() const;

  mutable QByteArray data_; /**< libavif reads from it while decoding. */
  mutable avifDecoder* decoder_ = nullptr;
  mutable bool failed_ = false;
  int current_ = -1;
};

/**
 * Qt's entry point for the handler: a static plugin linked into the app
 * (main.cpp imports it).
 */
class AvifPlugin : public QImageIOPlugin {
  Q_OBJECT
  Q_PLUGIN_METADATA(IID QImageIOHandlerFactoryInterface_iid FILE "avif.json")

 public:
  Capabilities capabilities(QIODevice* device,
                            const QByteArray& format) const override;
  QImageIOHandler* create(QIODevice* device,
                          const QByteArray& format) const override;
};

}  // namespace owl::media::formats

#endif  // AVIFHANDLER_H
