// SPDX-License-Identifier: BSD-3-Clause

#ifndef PICTURES_H
#define PICTURES_H

/**
 * @file
 * The shell's pictures: a landscape drawn from a file's name, always the same
 * for the same name, in place of the thumbnails and the videos' frames.
 */

#include <QImage>
#include <QQuickImageProvider>
#include <QSize>
#include <QString>

namespace owl::shell {

/** `encoded`, a file's URL, can end in `?shape=<width>x<height>`: its own
 * shape. */
QImage picture(const QString& encoded, QSize within);

/** image://thumb/…, image://strip/… and image://seek/…. */
class Pictures : public QQuickImageProvider {
 public:
  Pictures() : QQuickImageProvider(QQuickImageProvider::Image) {}
  QImage requestImage(const QString& id, QSize* size,
                      const QSize& requested) override;
};

}  // namespace owl::shell

#endif  // PICTURES_H
