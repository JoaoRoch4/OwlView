// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIAINFO_H
#define MEDIAINFO_H

#include <qqmlregistration.h>

#include <QHash>
#include <QList>
#include <QMediaPlayer>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QString>
#include <QVariantList>

// What is playing and how, for the info tab, as sections of label/value
// rows ([{title, rows: [{label, value}]}]), already worded: the file, its
// tags, the video and audio streams, which decoder is at work (hardware
// MediaCodec, with the Android component's name, or FFmpeg in software, told
// by the frames' format) and the renderer's graphics API. QML only shows it.
class MediaInfo : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(
      QMediaPlayer* player READ player WRITE setPlayer NOTIFY playerChanged)
  Q_PROPERTY(
      QQuickWindow* window READ window WRITE setWindow NOTIFY windowChanged)
  Q_PROPERTY(QVariantList sections READ sections NOTIFY sectionsChanged)

 public:
  explicit MediaInfo(QObject* parent = nullptr);

  QMediaPlayer* player() const { return player_; }
  void setPlayer(QMediaPlayer* player);
  QQuickWindow* window() const { return window_; }
  void setWindow(QQuickWindow* window);
  QVariantList sections() const { return sections_; }

  // Reads everything again; the renderer's details exist once the window
  // has drawn.
  Q_INVOKABLE void refresh();

 signals:
  void playerChanged();
  void windowChanged();
  void sectionsChanged();

 private:
  enum class Decoding { kUnknown, kHardware, kSoftware };

  void watchFrames();
  QString hardwareDecoder(const QString& mime);

  QPointer<QMediaPlayer> player_;
  QPointer<QQuickWindow> window_;
  QList<QMetaObject::Connection> player_connections_;
  QMetaObject::Connection frame_connection_;
  QVariantList sections_;
  Decoding decoding_ = Decoding::kUnknown;
  QString frame_format_;              // The first frame's pixel format.
  QHash<QString, QString> decoders_;  // Android's hardware decoder by MIME.
};

#endif  // MEDIAINFO_H
