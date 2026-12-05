// SPDX-License-Identifier: BSD-3-Clause

#include "mediainfo.h"

#include <QFileInfo>
#include <QLocale>
#include <QMediaFormat>
#include <QMediaMetaData>
#include <QSGRendererInterface>
#include <QScreen>
#include <QSize>
#include <QUrl>
#include <QVideoFrame>
#include <QVideoFrameFormat>
#include <QVideoSink>
#include <utility>

#include "appversion.h"
#include "filebrowser.h"
#include "framepacing.h"
#include "imageinfo.h"
#include "mediaentry.h"
#include "timetext.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QThread>
#include <QTimer>
#endif

namespace owl::media::playback {

namespace {

#ifdef Q_OS_ANDROID
constexpr int kWarmCodecsDelayMs = 5000;
#endif

owl::presentation::ui::InfoRow row(const QString& label, const QString& value) {
  return {label, value};
}

owl::presentation::ui::InfoSection section(
    const QString& title, const QList<owl::presentation::ui::InfoRow>& rows) {
  return {title, rows};
}

QString bitRate(qint64 bits_per_second) {
  if (bits_per_second >= 1000000) {
    return QStringLiteral("%1 Mb/s").arg(
        static_cast<double>(bits_per_second) / 1e6, 0, 'f', 1);
  }
  return QStringLiteral("%1 kb/s").arg(
      qRound64(static_cast<double>(bits_per_second) / 1e3));
}

/** The MIME type Android's MediaCodec knows a codec by. */
QString mimeFor(QMediaFormat::VideoCodec codec) {
  switch (codec) {
    case QMediaFormat::VideoCodec::H264:
      return QStringLiteral("video/avc");
    case QMediaFormat::VideoCodec::H265:
      return QStringLiteral("video/hevc");
    case QMediaFormat::VideoCodec::VP8:
      return QStringLiteral("video/x-vnd.on2.vp8");
    case QMediaFormat::VideoCodec::VP9:
      return QStringLiteral("video/x-vnd.on2.vp9");
    case QMediaFormat::VideoCodec::AV1:
      return QStringLiteral("video/av01");
    case QMediaFormat::VideoCodec::MPEG4:
      return QStringLiteral("video/mp4v-es");
    case QMediaFormat::VideoCodec::MPEG2:
      return QStringLiteral("video/mpeg2");
    default:
      return {};
  }
}

QString graphicsApiName(QSGRendererInterface::GraphicsApi api) {
  switch (api) {
    case QSGRendererInterface::OpenGL:
#ifdef Q_OS_ANDROID
      return QStringLiteral("OpenGL ES");
#else
      return QStringLiteral("OpenGL");
#endif
    case QSGRendererInterface::Vulkan:
      return QStringLiteral("Vulkan");
    case QSGRendererInterface::Direct3D11:
      return QStringLiteral("Direct3D 11");
    case QSGRendererInterface::Direct3D12:
      return QStringLiteral("Direct3D 12");
    case QSGRendererInterface::Metal:
      return QStringLiteral("Metal");
    case QSGRendererInterface::Software:
      return QStringLiteral("Software");
    default:
      return QStringLiteral("?");
  }
}

}  // namespace

MediaInfo::MediaInfo(QObject* parent) : owl::presentation::ui::Info(parent) {
#ifdef Q_OS_ANDROID
  // Android lists the codecs once per process (MediaCodecList keeps them),
  // asking the media service: done on a thread of its own a few seconds in,
  // clear of the QML's loading, so the Info tab's first opening doesn't on
  // the GUI thread (hardwareDecoder()).
  QTimer::singleShot(kWarmCodecsDelayMs, this, [] {
    QThread* warm = QThread::create([] {
      const QJniObject list("android/media/MediaCodecList", "(I)V",
                            static_cast<jint>(0));  // REGULAR_CODECS
      list.callObjectMethod("getCodecInfos",
                            "()[Landroid/media/MediaCodecInfo;");
      QJniEnvironment().checkAndClearExceptions();
    });
    QObject::connect(warm, &QThread::finished, warm, &QObject::deleteLater);
    warm->start();
  });
#endif
}

void MediaInfo::setPlayer(QMediaPlayer* player) {
  if (player == player_) return;
  for (const QMetaObject::Connection& connection :
       std::as_const(player_connections_)) {
    disconnect(connection);
  }
  player_connections_.clear();
  player_ = player;
  if (player_) {
    player_connections_ = {
        connect(player_, &QMediaPlayer::sourceChanged, this,
                [this] {
                  decoding_ = Decoding::kUnknown;
                  frame_format_.clear();
                  watchFrames();
                  refresh();
                }),
        connect(player_, &QMediaPlayer::metaDataChanged, this,
                &MediaInfo::refresh),
        connect(player_, &QMediaPlayer::durationChanged, this,
                &MediaInfo::refresh),
        connect(player_, &QMediaPlayer::hasVideoChanged, this,
                &MediaInfo::refresh),
        connect(player_, &QMediaPlayer::hasAudioChanged, this,
                &MediaInfo::refresh),
        connect(player_, &QMediaPlayer::tracksChanged, this,
                &MediaInfo::refresh),
        connect(player_, &QMediaPlayer::activeTracksChanged, this,
                &MediaInfo::refresh),
        // The sink comes with the output, which QML may set after the player.
        connect(player_, &QMediaPlayer::videoOutputChanged, this,
                &MediaInfo::watchFrames),
    };
    watchFrames();
  }
  emit playerChanged();
  refresh();
}

void MediaInfo::setWindow(QQuickWindow* window) {
  if (window == window_) return;
  window_ = window;
  emit windowChanged();
  refresh();
}

void MediaInfo::setImage(const QUrl& image) {
  if (image == image_) return;
  image_ = image;
  emit imageChanged();
  refresh();
}

void MediaInfo::setImageAnimated(bool animated) {
  if (animated == image_animated_) return;
  image_animated_ = animated;
  emit imageChanged();
  refresh();
}

QList<owl::presentation::ui::InfoSection> MediaInfo::gather(const QUrl&) {
  QList<owl::presentation::ui::InfoSection> sections;
  double video_fps = 0;  // For the screen's row (Rendering).
  if (!image_.isEmpty()) {
    // A picture: the player is empty meanwhile (PlayerSession::showImage).
    sections = imageSections(image_, image_animated_,
                             owl::storage::FileBrowser::storagePath());
  } else if (player_ && !player_->source().isEmpty()) {
    const QUrl source = player_->source();
    const QMediaMetaData meta = player_->metaData();

    QList<owl::presentation::ui::InfoRow> file{
        row(tr("Name"), owl::library::database::sources::nameOf(source))};
    const QVariant format = meta.value(QMediaMetaData::FileFormat);
    if (format.isValid()) {
      file.append(
          row(tr("Format"), QMediaFormat::fileFormatDescription(
                                format.value<QMediaFormat::FileFormat>())));
    }
    if (player_->duration() > 0) {
      file.append(row(tr("Duration"),
                      owl::presentation::ui::clockText(player_->duration())));
    }
    if (source.scheme().startsWith(QLatin1String("http"))) {
      file.append(row(tr("Source"), tr("Link (%1)").arg(source.host())));
    } else {
      const qint64 size = QFileInfo(source.isLocalFile() ? source.toLocalFile()
                                                         : source.toString())
                              .size();
      if (size > 0) {
        file.append(row(tr("Size"), QLocale().formattedDataSize(size)));
      }
    }
    sections.append(section(tr("File"), file));

    QList<owl::presentation::ui::InfoRow> tags;
    for (const QMediaMetaData::Key key :
         {QMediaMetaData::Title, QMediaMetaData::ContributingArtist,
          QMediaMetaData::AlbumArtist, QMediaMetaData::AlbumTitle,
          QMediaMetaData::TrackNumber, QMediaMetaData::Genre,
          QMediaMetaData::Date, QMediaMetaData::Author,
          QMediaMetaData::Publisher, QMediaMetaData::Copyright,
          QMediaMetaData::Language, QMediaMetaData::Description,
          QMediaMetaData::Comment}) {
      const QString value = meta.stringValue(key);
      if (!value.isEmpty()) {
        tags.append(row(QMediaMetaData::metaDataKeyToString(key), value));
      }
    }
    if (!tags.isEmpty()) sections.append(section(tr("Tags"), tags));

    if (player_->hasVideo()) {
      QList<owl::presentation::ui::InfoRow> video;
      const auto codec = meta.value(QMediaMetaData::VideoCodec)
                             .value<QMediaFormat::VideoCodec>();
      if (codec != QMediaFormat::VideoCodec::Unspecified) {
        video.append(
            row(tr("Codec"), QMediaFormat::videoCodecDescription(codec)));
      }
      const QSize size = meta.value(QMediaMetaData::Resolution).toSize();
      if (!size.isEmpty()) {
        video.append(row(
            tr("Resolution"),
            QStringLiteral("%1 × %2").arg(size.width()).arg(size.height())));
      }
      const int rotation = meta.value(QMediaMetaData::Orientation).toInt();
      if (rotation != 0) {
        video.append(row(tr("Rotation"), QStringLiteral("%1°").arg(rotation)));
      }
      const qreal fps = meta.value(QMediaMetaData::VideoFrameRate).toReal();
      video_fps = fps;
      if (fps > 0) {
        video.append(row(tr("Frame rate"),
                         QStringLiteral("%1 fps").arg(fps, 0, 'g', 4)));
      }
      const qint64 video_bits =
          meta.value(QMediaMetaData::VideoBitRate).toLongLong();
      if (video_bits > 0) {
        video.append(row(tr("Bit rate"), bitRate(video_bits)));
      }
      const QVariant hdr = meta.value(QMediaMetaData::HasHdrContent);
      if (hdr.isValid()) {
        video.append(row(tr("HDR"), hdr.toBool() ? tr("Yes") : tr("No")));
      }

      QString decoder = tr("Waiting for the first frame");
      if (decoding_ == Decoding::kSoftware) {
        decoder = tr("Software (FFmpeg)");
      } else if (decoding_ == Decoding::kHardware) {
        const QString name = hardwareDecoder(mimeFor(codec));
        decoder = name.isEmpty() ? tr("Hardware (MediaCodec)")
                                 : tr("Hardware (MediaCodec %1)").arg(name);
      }
      video.append(row(tr("Decoder"), decoder));
      if (!frame_format_.isEmpty()) {
        video.append(row(tr("Frames"), frame_format_));
      }
      sections.append(section(tr("Video"), video));
    }

    if (player_->hasAudio()) {
      QList<owl::presentation::ui::InfoRow> audio;
      const auto codec = meta.value(QMediaMetaData::AudioCodec)
                             .value<QMediaFormat::AudioCodec>();
      if (codec != QMediaFormat::AudioCodec::Unspecified) {
        audio.append(
            row(tr("Codec"), QMediaFormat::audioCodecDescription(codec)));
      }
      const qint64 audio_bits =
          meta.value(QMediaMetaData::AudioBitRate).toLongLong();
      if (audio_bits > 0) {
        audio.append(row(tr("Bit rate"), bitRate(audio_bits)));
      }
      // Qt's FFmpeg backend decodes audio itself.
      audio.append(row(tr("Decoder"), tr("Software (FFmpeg)")));
      sections.append(section(tr("Audio"), audio));
    }
  }

  if (window_) {
    QList<owl::presentation::ui::InfoRow> rendering;
    if (const QSGRendererInterface* renderer = window_->rendererInterface()) {
      rendering.append(
          row(tr("Graphics API"), graphicsApiName(renderer->graphicsApi())));
    }
    // The screen's rate now (ScreenRate picks it while a video plays alone),
    // and how many refreshes each of the video's frames shows for.
    if (const QScreen* screen = window_->screen()) {
      const double hz = screen->refreshRate();
      const int per_frame = framepacing::refreshesPerFrame(hz, video_fps);
      rendering.append(row(tr("Screen"),
                           per_frame > 0 ? tr("%1 Hz, %n refresh(es) per frame",
                                              nullptr, per_frame)
                                               .arg(hz, 0, 'g', 4)
                                         : tr("%1 Hz").arg(hz, 0, 'g', 4)));
    }
    if (!rendering.isEmpty()) {
      sections.append(section(tr("Rendering"), rendering));
    }
  }

  // The app's version, last (the user's request of 2026-11-28).
  sections.append(
      owl::core::appversion::section(owl::core::appversion::version()));
  return sections;
}

void MediaInfo::watchFrames() {
  disconnect(frame_connection_);
  QVideoSink* sink = player_ ? player_->videoSink() : nullptr;
  if (!sink) return;
  frame_connection_ = connect(
      sink, &QVideoSink::videoFrameChanged, this,
      [this](const QVideoFrame& frame) {
        if (!frame.isValid()) return;
        disconnect(frame_connection_);
        // MediaCodec frames stay on the GPU, as an external OES texture;
        // FFmpeg's software frames come as plain YUV in memory.
        frame_format_ =
            QVideoFrameFormat::pixelFormatToString(frame.pixelFormat());
        decoding_ = frame.pixelFormat() ==
                                QVideoFrameFormat::Format_SamplerExternalOES ||
                            frame.handleType() != QVideoFrame::NoHandle
                        ? Decoding::kHardware
                        : Decoding::kSoftware;
        refresh();
      });
}

QString MediaInfo::hardwareDecoder(const QString& mime) {
  if (mime.isEmpty()) return {};
  const auto cached = decoders_.constFind(mime);
  if (cached != decoders_.cend()) return *cached;
  QString found;
#ifdef Q_OS_ANDROID
  // Like FFmpeg's MediaCodec wrapper: the first decoder in MediaCodecList
  // for the type, skipping Android's software ones and secure variants.
  QJniEnvironment env;
  const QJniObject list("android/media/MediaCodecList", "(I)V",
                        static_cast<jint>(0));  // REGULAR_CODECS
  const QJniObject infos = list.callObjectMethod(
      "getCodecInfos", "()[Landroid/media/MediaCodecInfo;");
  if (!env.checkAndClearExceptions() && infos.isValid()) {
    const auto array = infos.object<jobjectArray>();
    const jsize count = env->GetArrayLength(array);
    for (jsize i = 0; i < count && found.isEmpty(); ++i) {
      const QJniObject info =
          QJniObject::fromLocalRef(env->GetObjectArrayElement(array, i));
      if (info.callMethod<jboolean>("isEncoder")) continue;
      const QString name =
          info.callObjectMethod("getName", "()Ljava/lang/String;").toString();
      if (name.startsWith(QLatin1String("OMX.google.")) ||
          name.startsWith(QLatin1String("c2.android.")) ||
          name.endsWith(QLatin1String(".secure"))) {
        continue;
      }
      const QJniObject types =
          info.callObjectMethod("getSupportedTypes", "()[Ljava/lang/String;");
      const auto type_array = types.object<jobjectArray>();
      const jsize type_count = env->GetArrayLength(type_array);
      for (jsize t = 0; t < type_count; ++t) {
        const QJniObject type =
            QJniObject::fromLocalRef(env->GetObjectArrayElement(type_array, t));
        if (type.toString().compare(mime, Qt::CaseInsensitive) == 0) {
          found = name;
          break;
        }
      }
    }
  }
  env.checkAndClearExceptions();
#endif
  decoders_.insert(mime, found);
  return found;
}

}  // namespace owl::media::playback

#include "moc_mediainfo.cpp"  // IWYU pragma: keep
