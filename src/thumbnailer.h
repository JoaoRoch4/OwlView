// SPDX-License-Identifier: BSD-3-Clause

#ifndef THUMBNAILER_H
#define THUMBNAILER_H

#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QUrl>

// Makes a playlist entry's thumbnail (a JPEG in the app's cache, at the
// media's own shape, at most 640 pixels a side) and reads its duration, one
// entry at a time on a worker thread, with Android's MediaMetadataRetriever,
// which reads content:// URIs and http(s) links alike. Audio files give their
// embedded cover art, if any. Pictures are scaled with QImageReader, also
// elsewhere; videos elsewhere get nothing.
class Thumbnailer : public QObject {
  Q_OBJECT

 public:
  explicit Thumbnailer(QObject* parent = nullptr);
  ~Thumbnailer() override;

  // Where source's thumbnail goes; the file may not exist yet.
  static QString fileFor(const QUrl& source);
  // A thumbnail's shape, width / height, from its file (0 if unreadable):
  // thumbnails are never cropped, so it is the media's.
  static double aspectOf(const QString& file);
  // Where the scene preview (ScenePreview) keeps source's scene number scene.
  static QString sceneFileFor(const QUrl& source, int scene);
  // Where the seek bar's preview (SeekPreview) keeps the frame at second.
  static QString seekFileFor(const QUrl& source, qint64 second);
  // Makes source's thumbnail and reads its length; with a thumbnail from an
  // earlier run, only its length (the file browser doesn't keep lengths).
  void request(const QUrl& source);
  // A link's thumbnail from the picture its page names (yt-dlp's
  // "thumbnail"), downloaded (imagefetch: libcurl, libwebp); no length.
  void requestImage(const QUrl& source, const QUrl& image);

 signals:
  // file is empty when no picture could be made; durationMs is -1 when
  // unknown; aspect (width / height) is 0 without a picture.
  void ready(const QUrl& source, const QString& file, qint64 durationMs,
             double aspect);

 private:
  QThreadPool pool_;
};

#endif  // THUMBNAILER_H
