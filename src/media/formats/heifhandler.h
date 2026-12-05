// SPDX-License-Identifier: BSD-3-Clause

#ifndef HEIFHANDLER_H
#define HEIFHANDLER_H

#include <QByteArray>
#include <QIODevice>
#include <QImage>
#include <QImageIOHandler>
#include <QImageIOPlugin>
#include <QSize>
#include <QVariant>

namespace owl::media::formats {

/**
 * HEIC/HEIF pictures (iPhones', many Android cameras'), for everything in the
 * app that reads pictures through Qt (2026-10-20, the user's choice: Android's
 * decoder rather than libheif). Android only: HeifDecoder.kt over
 * ImageDecoder, which turns the picture as its EXIF says, so the size given is
 * the one shown. A size asked (ScaledSize: thumbnails, the screen) is decoded
 * at that size, not scaled afterwards.
 */
class HeifHandler : public QImageIOHandler {
 public:
  /** Whether device holds HEIF: an ISO BMFF "ftyp" with a HEIF brand. */
  static bool canRead(QIODevice* device);

  bool canRead() const override;
  bool read(QImage* image) override;
  QVariant option(ImageOption option) const override;
  void setOption(ImageOption option, const QVariant& value) override;
  bool supportsOption(ImageOption option) const override;

 private:
  /** The file, read once. */
  const QByteArray& data() const;

  mutable QByteArray data_;
  mutable bool data_read_ = false;
  mutable QSize size_; /**< Shown; empty until asked. */
  QSize scaled_size_;
  bool read_ = false;
};

/**
 * Qt's entry point for the handler: a static plugin linked into the app
 * (main.cpp imports it on Android).
 */
class HeifPlugin : public QImageIOPlugin {
  Q_OBJECT
  Q_PLUGIN_METADATA(IID QImageIOHandlerFactoryInterface_iid FILE "heif.json")

 public:
  Capabilities capabilities(QIODevice* device,
                            const QByteArray& format) const override;
  QImageIOHandler* create(QIODevice* device,
                          const QByteArray& format) const override;
};

}  // namespace owl::media::formats

#endif  // HEIFHANDLER_H
