// SPDX-License-Identifier: BSD-3-Clause

#include "videostats.h"

#include <owl/async/registry.h>

#include <QCoreApplication>
#include <QLocale>
#include <QMediaFormat>
#include <QMediaMetaData>
#include <QScreen>
#include <QStringList>
#include <QVideoFrame>
#include <QVideoSink>
#include <utility>

#include "deviceinfo.h"
#include "framepacing.h"
#include "processor.h"

namespace owl::media::stats {

namespace {

using owl::presentation::ui::InfoRow;

constexpr int kEveryMs = 1000;
constexpr double kMsPerSecond = 1000;

/** value, with decimals at most: "29.9", and "30" for 30.0. */
QString number(double value, int decimals) {
  QLocale locale;
  locale.setNumberOptions(QLocale::OmitGroupSeparator);
  const QString text = locale.toString(value, 'f', decimals);
  const QString zeros = locale.decimalPoint() + QString(decimals, u'0');
  return text.endsWith(zeros) ? text.chopped(zeros.size()) : text;
}

/** The parts there are, side by side. */
QString joined(QStringList parts) {
  parts.removeAll(QString());
  return parts.join(QStringLiteral(" · "));
}

void add(QList<InfoRow>& rows, const QString& label, const QString& value) {
  if (!value.isEmpty()) rows.append({label, value});
}

}  // namespace

VideoStats::VideoStats(QObject* parent) : QObject(parent) {
  timer_.setInterval(kEveryMs);
  connect(&timer_, &QTimer::timeout, this, [this] {
    if (gpu_) {
      now_.gpu = gpu_->renderer();
      now_.gpu_ms = gpu_->takeMean();
    }
    follow();  // The screen's rate changes with the video (RefreshRate).
    word();
    ask();
  });
}

VideoStats::~VideoStats() {
  if (gpu_) gpu_->setOn(false);
}

void VideoStats::setPlayer(QMediaPlayer* player) {
  if (player == player_) return;
  player_ = player;
  watch();
  emit playerChanged();
}

void VideoStats::setWindow(QQuickWindow* window) {
  if (window == window_) return;
  if (gpu_) gpu_->setOn(false);
  gpu_ = nullptr;
  window_ = window;
  watch();
  emit windowChanged();
}

void VideoStats::setDecoder(const QString& decoder) {
  if (decoder == decoder_) return;
  decoder_ = decoder;
  emit decoderChanged();
  if (active_) word();
}

void VideoStats::setActive(bool active) {
  if (active == active_) return;
  active_ = active;
  ++generation_;
  asked_ = false;
  now_ = {};
  watch();
  if (active_) {
    thread_.open();
    timer_.start();
    word();
    ask();
  } else {
    timer_.stop();
    thread_.close();
  }
  emit activeChanged();
}

void VideoStats::watch() {
  for (const QMetaObject::Connection& connection : std::as_const(watched_))
    disconnect(connection);
  watched_.clear();
  frames_->restart();
  if (active_ && window_) {
    if (!gpu_) gpu_ = new GpuTimer(window_);
    // On the render thread, right after the window took what there is to draw.
    watched_.append(connect(
        window_, &QQuickWindow::afterSynchronizing, this,
        [frames = frames_] { frames->synced(steadyNow()); },
        Qt::DirectConnection));
  }
  if (gpu_) gpu_->setOn(active_);
  if (active_ && player_) {
    watched_.append(connect(player_, &QMediaPlayer::sourceChanged, this,
                            [this] { frames_->restart(); }));
    watched_.append(connect(player_, &QMediaPlayer::videoOutputChanged, this,
                            &VideoStats::watchSink));
    watched_.append(connect(player_, &QMediaPlayer::playbackStateChanged, this,
                            &VideoStats::follow));
    watched_.append(connect(player_, &QMediaPlayer::playbackRateChanged, this,
                            &VideoStats::follow));
    watched_.append(connect(player_, &QMediaPlayer::metaDataChanged, this,
                            &VideoStats::follow));
  }
  watchSink();
  follow();
}

void VideoStats::watchSink() {
  disconnect(sink_connection_);
  QVideoSink* const sink = player_ ? player_->videoSink() : nullptr;
  if (!active_ || sink == nullptr) return;
  // On FFmpeg's thread, as the frame comes: the lambda holds only what any
  // thread may touch.
  sink_connection_ = connect(
      sink, &QVideoSink::videoFrameChanged, this,
      [frames = frames_](const QVideoFrame& frame) {
        if (frame.isValid()) frames->decoded(frame.startTime());
      },
      Qt::DirectConnection);
}

double VideoStats::refreshRate() const {
  return window_ && window_->screen() != nullptr
             ? window_->screen()->refreshRate()
             : 0;
}

void VideoStats::follow() {
  if (!player_) return;
  const double fps =
      player_->metaData().value(QMediaMetaData::VideoFrameRate).toReal() *
      player_->playbackRate();
  const double hz = refreshRate();
  frames_->setTarget(fps > 0 ? kMsPerSecond / fps : 0,
                     hz > 0 ? kMsPerSecond / hz : 0);
  frames_->setPlaying(player_->playbackState() == QMediaPlayer::PlayingState);
}

void VideoStats::ask() {
  if (asked_) return;
  asked_ = true;
  // The cores don't change while the panel is open: named once.
  thread_.post([self = QPointer<VideoStats>(this), generation = generation_,
                first = now_.usage.at_ns == 0] {
    const owl::async::Busy busy("read the phone's state");
    Reading reading{
        .processor = first ? owl::core::processor::names() : QString(),
        .usage = readUsage()};
    QMetaObject::invokeMethod(
        QCoreApplication::instance(),
        [self, generation, reading = std::move(reading)] {
          if (self) self->take(generation, reading);
        },
        Qt::QueuedConnection);
  });
}

void VideoStats::take(int generation, const Reading& reading) {
  if (generation != generation_) return;
  const bool first = now_.usage.at_ns == 0;
  if (!first) now_.cpu = cpuShare(now_.usage, reading.usage);
  now_.usage = reading.usage;
  if (first) now_.processor = reading.processor;
  asked_ = false;
  if (first) word();
}

void VideoStats::word() {
  Video video;
  video.decoder = decoder_;
  video.frames = frames_->counts(steadyNow());
  if (player_) {
    const QMediaMetaData meta = player_->metaData();
    video.size = meta.value(QMediaMetaData::Resolution).toSize();
    video.fps = meta.value(QMediaMetaData::VideoFrameRate).toReal();
    const QVariant codec = meta.value(QMediaMetaData::VideoCodec);
    if (codec.isValid()) {
      video.codec =
          QMediaFormat::videoCodecName(codec.value<QMediaFormat::VideoCodec>());
    }
    video.playing = player_->playbackState() == QMediaPlayer::PlayingState;
    video.rate = player_->playbackRate();
  }
  video.refresh_hz = refreshRate();
  QList<InfoRow> video_rows = videoRows(video);
  QList<InfoRow> phone_rows = phoneRows(now_);
  const double rate = video.fps * video.rate;
  QString note =
      rate > 0 ? tr("How long each frame stays on screen; the line: %1 ms")
                     .arg(number(kMsPerSecond / rate, 1))
               : tr("How long each frame stays on screen");
  if (video_rows == video_ && phone_rows == phone_ && note == graph_note_)
    return;
  video_ = std::move(video_rows);
  phone_ = std::move(phone_rows);
  graph_note_ = std::move(note);
  emit changed();
}

QList<InfoRow> VideoStats::videoRows(const Video& video) {
  QList<InfoRow> rows;
  add(rows, tr("Video"),
      joined(
          {video.size.isEmpty() ? QString()
                                : QStringLiteral("%1 × %2")
                                      .arg(video.size.width())
                                      .arg(video.size.height()),
           video.fps > 0 ? tr("%1 fps").arg(number(video.fps, 2)) : QString(),
           video.codec}));
  add(rows, tr("Decoder"), video.decoder);
  const FrameStats::Counts& frames = video.frames;
  add(rows, tr("Frames"),
      joined({video.playing ? tr("%1 fps").arg(number(frames.fps, 1))
                            : tr("Paused"),
              //: Frames of the video that never reached the screen.
              tr("%1 lost of %2").arg(frames.lost).arg(frames.decoded)}));
  if (video.refresh_hz > 0) {
    const int each = owl::media::playback::framepacing::refreshesPerFrame(
        video.refresh_hz, video.fps * video.rate);
    add(rows, tr("Screen"),
        joined({tr("%1 Hz").arg(number(video.refresh_hz, 1)),
                each > 0 ? tr("%n refresh(es) per frame", nullptr, each)
                         : QString()}));
  }
  return rows;
}

QList<InfoRow> VideoStats::phoneRows(const Phone& phone) {
  QList<InfoRow> rows;
  const QLocale locale;
  const auto size = [&locale](qint64 bytes) {
    return locale.formattedDataSize(bytes, 1,
                                    QLocale::DataSizeTraditionalFormat);
  };
  const Usage& usage = phone.usage;
  add(rows, tr("Processor"),
      joined({phone.processor, owl::core::deviceinfo::cores(usage.khz).replace(
                                   u'.', locale.decimalPoint())}));
  constexpr double kPercent = 100;
  add(rows, tr("App"),
      joined({phone.cpu
                  ? tr("%1 % of the CPU").arg(number(*phone.cpu * kPercent, 0))
                  : QString(),
              usage.resident > 0 ? size(usage.resident) : QString()}));
  add(rows, tr("GPU"),
      joined({phone.gpu,
              phone.gpu_ms ? tr("%1 ms per frame").arg(number(*phone.gpu_ms, 1))
                           : QString()}));
  if (usage.total > 0) {
    add(rows, tr("Memory"),
        tr("%1 free of %2").arg(size(usage.free), size(usage.total)));
  }
  if (const auto& battery = usage.battery) {
    add(rows, tr("Battery"),
        joined({battery->percent >= 0 ? tr("%1 %").arg(battery->percent)
                                      : QString(),
                battery->celsius > 0
                    ? tr("%1 °C").arg(number(battery->celsius, 1))
                    : QString(),
                battery->held_back ? tr("slowed down by heat") : QString()}));
  }
  return rows;
}

}  // namespace owl::media::stats

#include "moc_videostats.cpp"  // IWYU pragma: keep
