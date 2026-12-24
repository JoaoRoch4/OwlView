// SPDX-License-Identifier: BSD-3-Clause

#include "streambuffer.h"

#include <QCoreApplication>
#include <QMetaObject>
#include <algorithm>
#include <utility>

#include "applogcalls.h"
#include "streampair.h"

namespace owl::media::playback {
namespace {

constexpr int kLookMs = 250;

}  // namespace

StreamBuffer::StreamBuffer(QObject* parent) : QObject(parent) {
  timer_.setInterval(kLookMs);
  connect(&timer_, &QTimer::timeout, this, &StreamBuffer::look);
  // The player waits for its reads as it goes: none is left waiting.
  if (qApp) {
    connect(qApp, &QCoreApplication::aboutToQuit, this, &StreamBuffer::hangUp);
  }
}

StreamBuffer::~StreamBuffer() {
  if (device_ && player_) player_->setSource(QUrl());
  hangUp();
  drop();
}

bool StreamBuffer::takes(const QUrl& url) {
  if (url.scheme() != QLatin1String("http") &&
      url.scheme() != QLatin1String("https")) {
    return false;
  }
  // Lists of pieces: FFmpeg reads those itself.
  const QString path = url.path();
  return !path.endsWith(QLatin1String(".m3u8"), Qt::CaseInsensitive) &&
         !path.endsWith(QLatin1String(".mpd"), Qt::CaseInsensitive);
}

void StreamBuffer::hangUp() {
  if (device_) device_->hangUp();
}

void StreamBuffer::drop() {
  if (!fetch_) return;
  ending_.send([fetch = std::move(fetch_)] {});
  fetch_.reset();
}

void StreamBuffer::set(QMediaPlayer* player, const QUrl& source, bool keep) {
  hangUp();
  timer_.stop();
  disconnect(state_connection_);
  player->setSource(source);
  device_.reset();
  if (!keep) drop();
  show(false, 0, QString());
}

void StreamBuffer::open(QMediaPlayer* player, const QUrl& url,
                        const QUrl& audio) {
  hangUp();
  timer_.stop();
  disconnect(state_connection_);
  // The device reads the old one until the player lets go of it.
  std::shared_ptr<owl::connection::web::StreamSource> old;
  if (fetch_ &&
      (fetch_->url() != url || audio_ != audio || fetch_->look(0).failed)) {
    old = std::move(fetch_);
    fetch_.reset();
  }
  if (!fetch_) {
    if (audio.isEmpty()) {
      fetch_ = std::make_shared<owl::connection::web::StreamFetch>(url);
    } else {
      fetch_ = std::make_shared<owl::connection::web::StreamPair>(url, audio);
    }
    audio_ = audio;
  }
  auto device = std::make_unique<owl::connection::web::StreamDevice>(fetch_);
  player_ = player;
  player->setSourceDevice(device.get(), url);
  device_ = std::move(device);  // The last one goes now, out of the player.
  if (old) ending_.send([fetch = std::move(old)] {});
  gate_.reset();
  started_ = false;
  show(false, 0, tr("Buffering…"));
  // Queued: the session hears of the state first, then of a wait.
  state_connection_ = connect(player, &QMediaPlayer::playbackStateChanged, this,
                              &StreamBuffer::look, Qt::QueuedConnection);
  timer_.start();
}

std::shared_ptr<owl::connection::web::StreamFetch> StreamBuffer::fetch() const {
  if (!on() || device_->size() <= 0) return nullptr;
  if (auto picture = fetch_->picture()) return picture;
  return std::dynamic_pointer_cast<owl::connection::web::StreamFetch>(fetch_);
}

bool StreamBuffer::refused() const {
  return device_ && fetch_->look(0).refused;
}

void StreamBuffer::stopWaiting() {
  if (waiting_) show(false, reach_, QString());
}

void StreamBuffer::look() {
  if (!device_ || !player_) return;
  const QMediaPlayer::MediaStatus status = player_->mediaStatus();
  if (status == QMediaPlayer::LoadingMedia) return;
  if (status == QMediaPlayer::InvalidMedia || status == QMediaPlayer::NoMedia) {
    show(false, 0, QString());
    return;
  }
  const qint64 duration = player_->duration();
  const qint64 position = std::clamp<qint64>(player_->position(), 0, duration);
  const qint64 size = std::max<qint64>(device_->size(), 1);
  // Where in the file it plays, as if every second took as many bytes.
  const double per_ms =
      duration > 0 ? static_cast<double>(size) / static_cast<double>(duration)
                   : 0;
  const auto at = static_cast<qint64>(static_cast<double>(position) * per_ms);
  const auto now = fetch_->look(at);
  const double reach =
      static_cast<double>(now.ahead_to) / static_cast<double>(size);
  // Nothing more will come, or no saying how far it is: the player decides.
  if (now.whole || now.failed || per_ms <= 0) {
    // Played first: who asks between the two sees it play all along.
    if (waiting_) player_->play();
    show(false, now.whole ? 1 : reach, QString());
    if (now.whole) timer_.stop();
    return;
  }
  const BufferGate::Look look{
      .ahead_ms =
          static_cast<qint64>(static_cast<double>(now.ahead_to - at) / per_ms),
      .left_ms = duration - position,
      .pace = now.speed / per_ms / 1000,
      .rate = player_->playbackRate()};
  if (waiting_) {
    if (!gate_.enough(look)) {
      const qint64 wanted = std::max<qint64>(gate_.wanted(look), 1);
      show(true, reach,
           tr("Buffering… %1%")
               .arg(std::min<qint64>(
                   99, std::max<qint64>(look.ahead_ms, 0) * 100 / wanted)));
      return;
    }
    owl::core::applog::info(
        owl::core::applog::kMedia,
        "stream: waited {} ms, {} ms ahead, comes at {:.2f}x",
        waited_.elapsed(), look.ahead_ms, look.pace);
    started_ = true;
    player_->play();
    show(false, reach, QString());
    return;
  }
  const bool playing = player_->playbackState() == QMediaPlayer::PlayingState;
  if (playing && (started_ ? BufferGate::dry(look) : !gate_.enough(look))) {
    if (started_) gate_.ranDry();
    waited_.start();
    show(true, reach, tr("Buffering…"));
    player_->pause();
    return;
  }
  started_ = started_ || playing;
  show(false, reach, QString());
}

void StreamBuffer::show(bool waiting, double reach, const QString& status) {
  // The bar's few hundred pixels: a smaller step is no change to see.
  const bool moved = qAbs(reach - reach_) >= 0.002 ||
                     (reach != reach_ && (reach == 0 || reach == 1));
  if (waiting == waiting_ && status == status_ && !moved) return;
  waiting_ = waiting;
  status_ = status;
  if (moved) reach_ = reach;
  emit changed();
}

}  // namespace owl::media::playback

#include "moc_streambuffer.cpp"  // IWYU pragma: keep
