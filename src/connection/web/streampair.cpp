// SPDX-License-Identifier: BSD-3-Clause

#include "streampair.h"

#include <QtEndian>
#include <algorithm>
#include <cstring>
#include <utility>

#include "applogcalls.h"

namespace owl::connection::web {

namespace {

/** What a head's first read asks for: YouTube's fit in it. */
constexpr qint64 kFirstRead = qint64{8} * 1024;

}  // namespace

StreamPair::StreamPair(const QUrl& video, const QUrl& audio)
    : StreamPair(video, audio, StreamFetch::Options()) {}

StreamPair::StreamPair(const QUrl& video, const QUrl& audio,
                       const StreamFetch::Options& options)
    : video_(std::make_shared<StreamFetch>(video, options)),
      audio_(std::make_shared<StreamFetch>(audio, options)) {}

void StreamPair::wake() {
  video_->wake();
  audio_->wake();
}

QByteArray StreamPair::bytesOf(StreamFetch& file, qint64 at, qint64 length,
                               const std::atomic<bool>& gone) {
  QByteArray bytes(length, Qt::Uninitialized);
  qint64 there = 0;
  while (there < length) {
    const qint64 more =
        file.read(at + there, bytes.data() + there, length - there, gone);
    if (more <= 0) break;
    there += more;
  }
  bytes.truncate(there);
  return bytes;
}

std::optional<QByteArray> StreamPair::headOf(StreamFetch& file,
                                             const std::atomic<bool>& gone) {
  qint64 length = kFirstRead;
  while (true) {
    const QByteArray start = bytesOf(file, 0, length, gone);
    const auto needed = Mp4Pair::headLength(start);
    if (!needed) return std::nullopt;
    if (*needed <= start.size()) return start.first(*needed);
    if (start.size() < length) return std::nullopt;  // No more came.
    length = std::max(*needed, length * 2);
  }
}

bool StreamPair::ready(const std::atomic<bool>& gone) {
  {
    const owl::core::MutexLocker lock(&mutex_);
    if (pair_ || refused_) return pair_ != nullptr && !gone;
  }
  std::optional<Mp4Pair> made;
  if (video_->ready(gone) && audio_->ready(gone)) {
    const auto video = headOf(*video_, gone);
    const auto audio = video ? headOf(*audio_, gone) : std::nullopt;
    if (video && audio) {
      made = Mp4Pair::make(*video, video_->look(0).size, *audio,
                           audio_->look(0).size);
    }
  }
  if (gone) return false;  // Not refused: it may be opened again.
  const owl::core::MutexLocker lock(&mutex_);
  if (made) {
    owl::core::applog::info(owl::core::applog::kWeb,
                            "stream: picture and sound as one, {} pieces, {} "
                            "bytes",
                            made->pieces().size() - 1, made->size());
    pair_ = std::make_shared<const Mp4Pair>(*std::move(made));
  } else {
    owl::core::applog::warning(
        owl::core::applog::kWeb,
        "stream: the picture and the sound don't go together");
    refused_ = true;
  }
  return pair_ != nullptr;
}

StreamSource::Look StreamPair::look(qint64 at) const {
  std::shared_ptr<const Mp4Pair> pair;
  bool refused = false;
  {
    const owl::core::MutexLocker lock(&mutex_);
    pair = pair_;
    refused = refused_;
  }
  if (!pair) return {.refused = refused};
  using From = Mp4Pair::From;
  const Look video = video_->look(pair->thereOf(at, From::kVideo));
  const Look audio = audio_->look(pair->thereOf(at, From::kAudio));
  // It plays as far as both came.
  return {.size = pair->size(),
          .ahead_to = std::min(pair->atOf(From::kVideo, video.ahead_to),
                               pair->atOf(From::kAudio, audio.ahead_to)),
          .speed = video.speed + audio.speed,
          .whole = video.whole && audio.whole,
          .refused = false,
          .failed = video.failed || audio.failed};
}

qint64 StreamPair::idPlace(const Mp4Pair::Piece& piece,
                           const std::atomic<bool>& gone) {
  {
    const owl::core::MutexLocker lock(&mutex_);
    if (const auto known = ids_.constFind(piece.at); known != ids_.cend()) {
      return *known;
    }
  }
  const QByteArray start = bytesOf(
      *audio_, piece.there, std::min(piece.length, Mp4Pair::kIdWithin), gone);
  const qint64 within = Mp4Pair::trackIdAt(start);
  if (within < 0) return -1;
  // One moof and its mdat are all of it: a second moof further on would keep
  // its old number, and the player would take that sound for picture.
  const qint64 moof = qFromBigEndian<quint32>(start.constData());
  const QByteArray mdat = bytesOf(*audio_, piece.there + moof, 4, gone);
  if (mdat.size() < 4 ||
      moof + qFromBigEndian<quint32>(mdat.constData()) != piece.length) {
    return -1;
  }
  const owl::core::MutexLocker lock(&mutex_);
  return *ids_.insert(piece.at, piece.at + within);
}

qint64 StreamPair::read(qint64 at, char* to, qint64 most,
                        const std::atomic<bool>& gone) {
  std::shared_ptr<const Mp4Pair> pair;
  {
    const owl::core::MutexLocker lock(&mutex_);
    pair = pair_;
  }
  if (!pair) return -1;
  if (at >= pair->size()) return 0;
  const Mp4Pair::Piece& piece = pair->pieceAt(at);
  const qint64 into = at - piece.at;
  const qint64 length = std::min(most, piece.length - into);
  if (piece.from == Mp4Pair::From::kHead) {
    std::memcpy(to, pair->head().constData() + into,
                static_cast<std::size_t>(length));
    return length;
  }
  if (piece.from == Mp4Pair::From::kVideo) {
    return video_->read(piece.there + into, to, length, gone);
  }
  // Its track's number changed, if any of its bytes are among these.
  qint64 id_at = -1;
  if (into < Mp4Pair::kIdWithin) {
    id_at = idPlace(piece, gone);
    if (id_at < 0) return -1;  // Left, or a sound that would play as noise.
  }
  const qint64 there = audio_->read(piece.there + into, to, length, gone);
  if (id_at >= 0) {
    const QByteArray id = pair->audioId();
    for (qint64 i = 0; i < id.size(); ++i) {
      const qint64 place = id_at + i - at;
      if (place >= 0 && place < there) to[place] = id[i];
    }
  }
  return there;
}

}  // namespace owl::connection::web
