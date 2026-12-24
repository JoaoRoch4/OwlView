// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIAINFO_H
#define MEDIAINFO_H

#include <owl/external/qt/async/thread.h>
#include <qqmlregistration.h>

#include <QHash>
#include <QList>
#include <QMediaPlayer>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QString>
#include <QUrl>
#include <memory>

#include "info.h"
#include "inforows.h"

namespace owl::media::playback {

/**
 * How the player plays what is on show, for the info window's last
 * sections (InfoReader::extra), already worded: which decoder is at work
 * (hardware MediaCodec, with the Android component's name, or FFmpeg in
 * software, told by the frames' format), the renderer's graphics API and
 * the screen's rate, and the app's version; for a picture on show, its
 * Picture section (imageSections). The file itself is the window's page.
 */
class MediaInfo : public owl::presentation::ui::Info {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QMediaPlayer* player READ player WRITE setPlayer NOTIFY
                 playerChanged FINAL)
  Q_PROPERTY(QQuickWindow* window READ window WRITE setWindow NOTIFY
                 windowChanged FINAL)
  /**
   * The picture on show in the video's place (PlayerSession::image), if any:
   * its sections instead of the player's (imageSections).
   */
  Q_PROPERTY(QUrl image READ image WRITE setImage NOTIFY imageChanged FINAL)
  Q_PROPERTY(bool imageAnimated READ imageAnimated WRITE setImageAnimated NOTIFY
                 imageChanged FINAL)
  /** What decodes the video, as its section says; empty without one. */
  Q_PROPERTY(
      QString videoDecoder READ videoDecoder NOTIFY sectionsChanged FINAL)

 public:
  explicit MediaInfo(QObject* parent = nullptr);

  QMediaPlayer* player() const { return player_; }
  void setPlayer(QMediaPlayer* player);
  QQuickWindow* window() const { return window_; }
  void setWindow(QQuickWindow* window);
  QUrl image() const { return image_; }
  void setImage(const QUrl& image);
  bool imageAnimated() const { return image_animated_; }
  void setImageAnimated(bool animated);
  QString videoDecoder() const { return video_decoder_; }

 signals:
  void playerChanged();
  void windowChanged();
  void imageChanged();

 protected:
  /**
   * Everything read again (Info::refresh()); the renderer's details exist
   * once the window has drawn. On the GUI thread: it reads the player.
   */
  QList<owl::presentation::ui::InfoSection> gather(const QUrl& url) override;

 private:
  enum class Decoding { kUnknown, kHardware, kSoftware };

  void watchFrames();
  QString hardwareDecoder(const QString& mime);

  QPointer<QMediaPlayer> player_;
  QPointer<QQuickWindow> window_;
  QList<QMetaObject::Connection> player_connections_;
  QMetaObject::Connection frame_connection_;
  QUrl image_;
  bool image_animated_ = false;
  Decoding decoding_ = Decoding::kUnknown;
  QString video_decoder_;
  QString frame_format_;             /**< The first frame's pixel format. */
  QHash<QString, QString> decoders_; /**< Android's hardware decoder by MIME. */
#ifdef Q_OS_ANDROID
  /** Lists the codecs, once; joined with this. */
  std::unique_ptr<owl::async::thread<QThread>> warm_;
#endif
};

}  // namespace owl::media::playback

#endif  // MEDIAINFO_H
