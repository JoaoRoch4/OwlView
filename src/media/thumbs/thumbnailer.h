// SPDX-License-Identifier: BSD-3-Clause

#ifndef THUMBNAILER_H
#define THUMBNAILER_H

#include <QString>
#include <QUrl>

namespace owl::media::thumbs {

/**
 * Where the scene preview (ScenePreview) and the seek bar's preview
 * (SeekPreview) keep their frames, as JPEGs in the app's cache. The files
 * are `<cache>/thumbnails/<sha1 of the source>-…`. The thumbnails themselves
 * are ThumbService's since 2026-10-18; this made them before.
 */
class Thumbnailer {
 public:
  Thumbnailer() = delete;

  /** Scene number scene of source. */
  static QString sceneFileFor(const QUrl& source, int scene);
  /**
   * The frame of source at second, 512 px wide. Its name ends
   * `-t<second>-512.jpg` (the 320 px ones of before aren't taken for it).
   */
  static QString seekFileFor(const QUrl& source, qint64 second);
};

}  // namespace owl::media::thumbs

#endif  // THUMBNAILER_H
