// SPDX-License-Identifier: BSD-3-Clause

#ifndef THUMBNAILER_H
#define THUMBNAILER_H

#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QUrl>

// Makes a playlist entry's thumbnail (a JPEG in the app's cache) and reads
// its duration, one entry at a time on a worker thread, with Android's
// MediaMetadataRetriever, which reads content:// URIs and http(s) links alike.
// Audio files give their embedded cover art, if any. Elsewhere it finds
// nothing.
class Thumbnailer : public QObject {
  Q_OBJECT

 public:
  explicit Thumbnailer(QObject* parent = nullptr);
  ~Thumbnailer() override;

  // Where source's thumbnail goes; the file may not exist yet.
  static QString fileFor(const QUrl& source);
  // Where the scene preview (ScenePreview) keeps source's scene number scene.
  static QString sceneFileFor(const QUrl& source, int scene);
  // Where the seek bar's preview (SeekPreview) keeps the frame at second.
  static QString seekFileFor(const QUrl& source, qint64 second);
  void request(const QUrl& source);

 signals:
  // file is empty when no picture could be made; durationMs is -1 when
  // unknown.
  void ready(const QUrl& source, const QString& file, qint64 durationMs);

 private:
  QThreadPool pool_;
};

#endif  // THUMBNAILER_H
