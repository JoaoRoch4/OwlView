// SPDX-License-Identifier: BSD-3-Clause

#include "mp4pair.h"

#include <QtEndian>
#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <limits>

namespace owl::connection::web {

namespace {

/** A head past this is no video's: a page, a file of another kind. */
constexpr qint64 kMostHead = qint64{16} * 1024 * 1024;

/** Big-endian numbers, read and written, as an MP4 has them. */
template <typename Number>
std::optional<Number> numberAt(QByteArrayView bytes, qint64 at) {
  if (at < 0 || at + qint64{sizeof(Number)} > bytes.size()) return std::nullopt;
  return qFromBigEndian<Number>(bytes.data() + at);
}
template <typename Number>
void append(QByteArray& to, Number number) {
  std::array<char, sizeof(Number)> bytes{};
  qToBigEndian(number, bytes.data());
  to.append(bytes.data(), bytes.size());
}
template <typename Number>
void overwrite(QByteArray& in, qint64 at, Number number) {
  qToBigEndian(number, in.data() + at);
}

/** A box: its name, where it starts and ends, where what it holds starts. */
struct Box {
  QByteArrayView name;
  qint64 at = 0;
  qint64 end = 0;
  qint64 body = 0;
};

/** The box at at; its end may lie past bytes. None when it isn't one. */
std::optional<Box> boxAt(QByteArrayView bytes, qint64 at) {
  const auto length = numberAt<quint32>(bytes, at);
  if (!length || at + 8 > bytes.size()) return std::nullopt;
  Box box{.name = bytes.sliced(at + 4, 4),
          .at = at,
          .end = at + *length,
          .body = at + 8};
  if (*length == 1) {
    const auto longer = numberAt<quint64>(bytes, at + 8);
    if (!longer || *longer > std::numeric_limits<qint64>::max() / 2) {
      return std::nullopt;
    }
    box.end = at + static_cast<qint64>(*longer);
    box.body = at + 16;
  }
  if (box.end < box.body) return std::nullopt;  // To the end (0), or broken.
  return box;
}

/** The first box called name in bytes, from at to end, all of it there. */
std::optional<Box> find(QByteArrayView bytes, QByteArrayView name, qint64 at,
                        qint64 end) {
  while (at < end) {
    const auto box = boxAt(bytes, at);
    if (!box || box->end > end) return std::nullopt;
    if (box->name == name) return box;
    at = box->end;
  }
  return std::nullopt;
}

QByteArrayView whole(QByteArrayView bytes, const Box& box) {
  return bytes.sliced(box.at, box.end - box.at);
}

void appendBox(QByteArray& to, QByteArrayView name, const QByteArray& body) {
  append<quint32>(to, static_cast<quint32>(body.size() + 8));
  to.append(name);
  to.append(body);
}

/** One of a file's pieces, as its `sidx` lists it. */
struct Segment {
  qint64 there = 0;
  quint32 length = 0;
  quint32 duration = 0;
  quint32 access = 0; /**< Whether it starts at a key frame. */
};

/** What a file's head says. */
struct File {
  QByteArray ftyp;
  QByteArray mvhd;
  QByteArray trak;
  QByteArray trex;
  quint32 track = 0;
  quint32 movie_scale = 0;
  quint32 scale = 0; /**< The list's time unit, in a second. */
  quint64 earliest = 0;
  std::vector<Segment> segments;
};

/** Where a `mvhd` or `tkhd` has the field after its two dates. */
qint64 pastDates(QByteArrayView box) {
  return box.size() > 8 && box[8] == 1 ? 8 + 4 + 16 : 8 + 4 + 8;
}

bool readSidx(QByteArrayView bytes, const Box& box, qint64 size, File& file) {
  qint64 at = box.body;
  const bool wide = at < bytes.size() && bytes[at] == 1;
  at += 4 + 4;  // The version and flags; the track.
  const auto scale = numberAt<quint32>(bytes, at);
  at += 4;
  std::optional<quint64> earliest;
  std::optional<quint64> first;
  if (wide) {
    earliest = numberAt<quint64>(bytes, at);
    first = numberAt<quint64>(bytes, at + 8);
    at += 16;
  } else {
    earliest = numberAt<quint32>(bytes, at);
    first = numberAt<quint32>(bytes, at + 4);
    at += 8;
  }
  const auto count = numberAt<quint16>(bytes, at + 2);
  at += 4;
  if (!scale || *scale == 0 || !earliest || !first || !count || *count == 0 ||
      *first > static_cast<quint64>(size)) {
    return false;
  }
  file.scale = *scale;
  file.earliest = *earliest;
  qint64 there = box.end + static_cast<qint64>(*first);
  for (int i = 0; i < *count; ++i, at += 12) {
    const auto length = numberAt<quint32>(bytes, at);
    const auto duration = numberAt<quint32>(bytes, at + 4);
    const auto access = numberAt<quint32>(bytes, at + 8);
    // The top bit: a list of lists, which none of these sites uses.
    if (!length || !duration || !access || (*length >> 31U) != 0) return false;
    file.segments.push_back({.there = there,
                             .length = *length,
                             .duration = *duration,
                             .access = *access});
    there += *length;
  }
  return there <= size;
}

std::optional<File> readHead(QByteArrayView bytes, qint64 size) {
  File file;
  const qint64 end = bytes.size();
  const auto ftyp = find(bytes, "ftyp", 0, end);
  const auto moov = find(bytes, "moov", 0, end);
  const auto sidx = find(bytes, "sidx", 0, end);
  if (!ftyp || !moov || !sidx || !readSidx(bytes, *sidx, size, file)) {
    return std::nullopt;
  }
  const auto mvhd = find(bytes, "mvhd", moov->body, moov->end);
  const auto trak = find(bytes, "trak", moov->body, moov->end);
  const auto mvex = find(bytes, "mvex", moov->body, moov->end);
  if (!mvhd || !trak || !mvex ||
      find(bytes, "trak", trak->end, moov->end)) {  // More than its own track.
    return std::nullopt;
  }
  const auto trex = find(bytes, "trex", mvex->body, mvex->end);
  const auto tkhd = find(bytes, "tkhd", trak->body, trak->end);
  if (!trex || !tkhd) return std::nullopt;
  file.ftyp = whole(bytes, *ftyp).toByteArray();
  file.mvhd = whole(bytes, *mvhd).toByteArray();
  file.trak = whole(bytes, *trak).toByteArray();
  file.trex = whole(bytes, *trex).toByteArray();
  const auto movie_scale = numberAt<quint32>(file.mvhd, pastDates(file.mvhd));
  const QByteArrayView track = whole(bytes, *tkhd);
  const auto id = numberAt<quint32>(track, pastDates(track));
  if (!movie_scale || !id || file.trex.size() < 16) return std::nullopt;
  file.movie_scale = *movie_scale;
  file.track = *id;
  return file;
}

/** trak with another number; keeps_edits: with its edit list, if any. */
QByteArray renumbered(const QByteArray& trak, quint32 id, bool keeps_edits) {
  QByteArray body;
  for (qint64 at = 8; at < trak.size();) {
    const auto box = boxAt(trak, at);
    if (!box || box->end > trak.size()) break;
    QByteArray one = whole(trak, *box).toByteArray();
    if (box->name == "tkhd") overwrite<quint32>(one, pastDates(one), id);
    if (box->name != "edts" || keeps_edits) body += one;
    at = box->end;
  }
  QByteArray made;
  appendBox(made, "trak", body);
  return made;
}

constexpr qint64 sidxLength(std::size_t count) {
  return 8 + 32 + (12 * static_cast<qint64>(count));
}

/**
 * track's `sidx` in the pair: each of its pieces reaches to its next one, the
 * other track's between them counted in, so the list leads to every piece.
 * past: from this box's end to the first piece of all.
 */
QByteArray sidxFor(const File& file, quint32 track,
                   const std::vector<qint64>& places, qint64 end, qint64 past) {
  QByteArray body;
  append<quint32>(body, 1U << 24U);  // Version 1: 64-bit places.
  append<quint32>(body, track);
  append<quint32>(body, file.scale);
  append<quint64>(body, file.earliest);
  append<quint64>(body, static_cast<quint64>(past + places.front()));
  append<quint16>(body, 0);
  append<quint16>(body, static_cast<quint16>(places.size()));
  for (std::size_t i = 0; i < places.size(); ++i) {
    const qint64 next = i + 1 < places.size() ? places[i + 1] : end;
    append<quint32>(body, static_cast<quint32>(next - places[i]));
    append<quint32>(body, file.segments[i].duration);
    append<quint32>(body, file.segments[i].access);
  }
  QByteArray made;
  appendBox(made, "sidx", body);
  return made;
}

}  // namespace

std::optional<qint64> Mp4Pair::headLength(QByteArrayView start) {
  qint64 at = 0;
  while (true) {
    if (at > kMostHead) return std::nullopt;
    if (at + 16 > start.size()) return at + 16;  // A box's length and name.
    const auto box = boxAt(start, at);
    if (!box || (at == 0 && box->name != "ftyp") || box->name == "moof" ||
        box->name == "mdat") {
      return std::nullopt;
    }
    if (box->name == "sidx") {
      return box->end <= kMostHead ? std::optional(box->end) : std::nullopt;
    }
    at = box->end;
  }
}

std::optional<Mp4Pair> Mp4Pair::make(QByteArrayView video, qint64 video_size,
                                     QByteArrayView audio, qint64 audio_size) {
  const auto picture = readHead(video, video_size);
  const auto sound = readHead(audio, audio_size);
  if (!picture || !sound || picture->track == 0 ||
      picture->track == std::numeric_limits<quint32>::max()) {
    return std::nullopt;
  }

  // The pieces in turns, by when each starts; the picture's first on a tie.
  Mp4Pair pair;
  pair.audio_id_ = picture->track + 1;
  std::vector<qint64> picture_at;
  std::vector<qint64> sound_at;
  qint64 at = 0;
  double picture_time = 0;
  double sound_time = 0;
  while (picture_at.size() < picture->segments.size() ||
         sound_at.size() < sound->segments.size()) {
    const bool picture_next = sound_at.size() == sound->segments.size() ||
                              (picture_at.size() < picture->segments.size() &&
                               picture_time <= sound_time);
    const File& file = picture_next ? *picture : *sound;
    std::vector<qint64>& places = picture_next ? picture_at : sound_at;
    const Segment& segment = file.segments[places.size()];
    places.push_back(at);
    pair.pieces_.push_back({.at = at,
                            .length = segment.length,
                            .from = picture_next ? From::kVideo : From::kAudio,
                            .there = segment.there});
    at += segment.length;
    (picture_next ? picture_time : sound_time) +=
        static_cast<double>(segment.duration) / file.scale;
  }
  const qint64 end = at;

  QByteArray mvhd = picture->mvhd;
  overwrite<quint32>(mvhd, mvhd.size() - 4, pair.audio_id_ + 1);  // The next.
  QByteArray sound_trex = sound->trex;
  overwrite<quint32>(sound_trex, 12, pair.audio_id_);
  QByteArray mvex;
  appendBox(mvex, "mvex", picture->trex + sound_trex);
  QByteArray moov;
  // An edit list counts in its movie's unit: the sound's holds only if the
  // picture's movie has the same.
  appendBox(moov, "moov",
            mvhd + picture->trak +
                renumbered(sound->trak, pair.audio_id_,
                           sound->movie_scale == picture->movie_scale) +
                mvex);
  pair.head_ = picture->ftyp + moov +
               sidxFor(*picture, picture->track, picture_at, end,
                       sidxLength(sound_at.size())) +
               sidxFor(*sound, pair.audio_id_, sound_at, end, 0);

  for (Piece& piece : pair.pieces_) piece.at += pair.head_.size();
  pair.pieces_.insert(pair.pieces_.begin(), Piece{.at = 0,
                                                  .length = pair.head_.size(),
                                                  .from = From::kHead,
                                                  .there = 0});
  pair.size_ = pair.head_.size() + end;
  return pair;
}

qint64 Mp4Pair::trackIdAt(QByteArrayView start) {
  // moof, its mfhd, then the one traf, whose first box is the tfhd.
  const auto moof = boxAt(start, 0);
  if (!moof || moof->name != "moof") return -1;
  for (qint64 at = moof->body; at < std::min(moof->end, start.size());) {
    const auto box = boxAt(start, at);
    if (!box) return -1;
    if (box->name == "traf") {
      const auto tfhd = boxAt(start, box->body);
      const bool there =
          tfhd && tfhd->name == "tfhd" && tfhd->body + 8 <= start.size();
      return there ? tfhd->body + 4 : -1;
    }
    at = box->end;
  }
  return -1;
}

QByteArray Mp4Pair::audioId() const {
  QByteArray bytes;
  append<quint32>(bytes, audio_id_);
  return bytes;
}

const Mp4Pair::Piece& Mp4Pair::pieceAt(qint64 at) const {
  const auto after = std::ranges::upper_bound(pieces_, at, {}, &Piece::at);
  return after == pieces_.begin() ? pieces_.front() : *std::prev(after);
}

qint64 Mp4Pair::thereOf(qint64 at, From from) const {
  qint64 end = 0;
  for (auto it = std::ranges::upper_bound(pieces_, at, {}, &Piece::at);
       it != pieces_.end(); ++it) {
    if (it->from == from) {
      end = it->there;
      break;
    }
  }
  const Piece& here = pieceAt(at);
  if (here.from == from)
    return here.there + std::min(at - here.at, here.length);
  if (end > 0) return end;
  // Past its last piece: its end.
  const auto last =
      std::ranges::find(pieces_.rbegin(), pieces_.rend(), from, &Piece::from);
  return last != pieces_.rend() ? last->there + last->length : 0;
}

qint64 Mp4Pair::atOf(From from, qint64 there) const {
  for (const Piece& piece : pieces_) {
    if (piece.from == from && there < piece.there + piece.length) {
      return piece.at + std::max<qint64>(there - piece.there, 0);
    }
  }
  return size_;
}

}  // namespace owl::connection::web
