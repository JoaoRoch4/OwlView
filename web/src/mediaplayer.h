// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIAPLAYER_H
#define MEDIAPLAYER_H

/**
 * @file
 * Qt Multimedia's part in the shell: the QML module with the types the
 * app's QML uses. A video is a still picture (ThumbPicture's) with the clock
 * running, and there is no sound.
 */

#include <qqmlregistration.h>

#include <QElapsedTimer>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QRectF>
#include <QTimer>
#include <QUrl>
#include <QVariant>

#include "double.h"

class QAudioOutput : public QObject {
  Q_OBJECT
  QML_NAMED_ELEMENT(AudioOutput)
  Q_PROPERTY(float volume MEMBER volume_ NOTIFY volumeChanged)
  Q_PROPERTY(bool muted MEMBER muted_ NOTIFY mutedChanged)

 public:
  using QObject::QObject;

 signals:
  void volumeChanged();
  void mutedChanged();

 private:
  float volume_ = 1;
  bool muted_ = false;
};

/** The outputs' watcher: there is one output, and it never changes. */
class QMediaDevices : public QObject {
  Q_OBJECT
  QML_NAMED_ELEMENT(MediaDevices)
  Q_PROPERTY(QVariant defaultAudioOutput READ defaultAudioOutput NOTIFY
                 audioOutputsChanged)

 public:
  using QObject::QObject;
  [[nodiscard]] QVariant defaultAudioOutput() const { return {}; }

 signals:
  void audioOutputsChanged();
};

/** The still picture of what plays. */
class QQuickVideoOutput : public QQuickItem {
  Q_OBJECT
  QML_NAMED_ELEMENT(VideoOutput)
  Q_PROPERTY(FillMode fillMode MEMBER fill_mode_ NOTIFY fillModeChanged)
  Q_PROPERTY(QRectF contentRect READ contentRect NOTIFY sourceRectChanged)
  Q_PROPERTY(QRectF sourceRect READ sourceRect NOTIFY sourceRectChanged)

 public:
  enum FillMode { Stretch, PreserveAspectFit, PreserveAspectCrop };
  Q_ENUM(FillMode)

  explicit QQuickVideoOutput(QQuickItem* parent = nullptr);

  void show(const QImage& picture);
  [[nodiscard]] QRectF contentRect() const;
  [[nodiscard]] QRectF sourceRect() const { return picture_.rect(); }

 signals:
  void fillModeChanged();
  void sourceRectChanged();

 protected:
  QSGNode* updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override;
  void geometryChange(const QRectF& next, const QRectF& before) override;

 private:
  QImage picture_;
  bool new_picture_ = false; /**< The texture is of the one before. */
  FillMode fill_mode_ = PreserveAspectFit;
};

class QMediaPlayer : public owl::shell::ObjectDouble {
  Q_OBJECT
  QML_NAMED_ELEMENT(MediaPlayer)
  Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
  Q_PROPERTY(
      qint64 duration READ duration WRITE setDuration NOTIFY durationChanged)
  Q_PROPERTY(
      qint64 position READ position WRITE setPosition NOTIFY positionChanged)
  Q_PROPERTY(qreal playbackRate MEMBER rate_ NOTIFY playbackRateChanged)
  Q_PROPERTY(int loops MEMBER loops_ NOTIFY loopsChanged)
  Q_PROPERTY(PlaybackState playbackState READ playbackState NOTIFY
                 playbackStateChanged)
  Q_PROPERTY(MediaStatus mediaStatus READ mediaStatus NOTIFY mediaStatusChanged)
  Q_PROPERTY(bool playing READ playing NOTIFY playbackStateChanged)
  Q_PROPERTY(bool seekable READ hasMedia NOTIFY mediaStatusChanged)
  Q_PROPERTY(bool hasVideo READ hasMedia NOTIFY mediaStatusChanged)
  Q_PROPERTY(bool hasAudio READ hasMedia NOTIFY mediaStatusChanged)
  Q_PROPERTY(float bufferProgress READ bufferProgress CONSTANT)
  Q_PROPERTY(Error error READ error NOTIFY errorChanged)
  Q_PROPERTY(QString errorString READ errorString NOTIFY errorChanged)
  Q_PROPERTY(QObject* videoOutput READ videoOutput WRITE setVideoOutput NOTIFY
                 videoOutputChanged)
  Q_PROPERTY(QObject* audioOutput READ audioOutput WRITE setAudioOutput NOTIFY
                 audioOutputChanged)

 public:
  enum PlaybackState { StoppedState, PlayingState, PausedState };
  Q_ENUM(PlaybackState)
  enum MediaStatus {
    NoMedia,
    LoadingMedia,
    LoadedMedia,
    StalledMedia,
    BufferingMedia,
    BufferedMedia,
    EndOfMedia,
    InvalidMedia,
  };
  Q_ENUM(MediaStatus)
  enum Error { NoError, ResourceError, FormatError, NetworkError };
  Q_ENUM(Error)
  enum Loops { Infinite = -1, Once = 1 };
  Q_ENUM(Loops)

  explicit QMediaPlayer(QObject* parent = nullptr);

  [[nodiscard]] QUrl source() const { return source_; }
  void setSource(const QUrl& source);
  [[nodiscard]] qint64 duration() const { return duration_; }
  void setDuration(qint64 duration);
  [[nodiscard]] qint64 position() const { return position_; }
  void setPosition(qint64 position);
  [[nodiscard]] QObject* videoOutput() const { return video_output_; }
  void setVideoOutput(QObject* output);
  [[nodiscard]] QObject* audioOutput() const { return audio_output_; }
  void setAudioOutput(QObject* output);
  [[nodiscard]] PlaybackState playbackState() const { return state_; }
  [[nodiscard]] MediaStatus mediaStatus() const {
    return hasMedia() ? BufferedMedia : NoMedia;
  }
  [[nodiscard]] bool playing() const { return state_ == PlayingState; }
  [[nodiscard]] bool hasMedia() const { return !source_.isEmpty(); }
  [[nodiscard]] float bufferProgress() const { return 1; }
  [[nodiscard]] Error error() const { return NoError; }
  [[nodiscard]] QString errorString() const { return {}; }

  Q_INVOKABLE void play() { turn(PlayingState); }
  Q_INVOKABLE void pause() { turn(PausedState); }
  Q_INVOKABLE void stop();

  bool take(const QString& name, const QJsonValue& value) override;

 signals:
  void sourceChanged();
  void durationChanged();
  void positionChanged();
  void playbackRateChanged();
  void loopsChanged();
  void playbackStateChanged();
  void mediaStatusChanged();
  void errorChanged();
  void errorOccurred(QMediaPlayer::Error error, const QString& errorString);
  void videoOutputChanged();
  void audioOutputChanged();

 private:
  void turn(PlaybackState state);
  void tick();
  void draw();

  QUrl source_;
  QString picture_; /**< What pictures.h draws for it. */
  qint64 duration_ = 0;
  qint64 position_ = 0;
  qreal rate_ = 1;
  int loops_ = Once;
  PlaybackState state_ = StoppedState;
  QPointer<QObject> video_output_;
  QPointer<QObject> audio_output_;
  QTimer timer_;
  QElapsedTimer clock_;
};

#endif  // MEDIAPLAYER_H
