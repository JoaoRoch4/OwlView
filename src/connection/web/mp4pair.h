// SPDX-License-Identifier: BSD-3-Clause

#ifndef MP4PAIR_H
#define MP4PAIR_H

#include <QByteArray>
#include <QByteArrayView>
#include <QtGlobal>
#include <optional>
#include <vector>

namespace owl::connection::web {

/**
 * A video and its sound, two files on the web, as the one MP4 the player
 * opens (YouTube in HD: past 360p it gives them apart). Nothing is converted
 * or copied: this says which bytes of which file go where. Each is a
 * fragmented MP4, a head (`ftyp`, `moov`, and the `sidx` that lists its
 * pieces) and then the pieces, each good by itself; so a file with one head
 * for both and the pieces taken in turns, by time, is a whole MP4 too, and the
 * player seeks in it by the two lists rewritten for the new places.
 *
 * The only bytes that change on the way are the number each piece gives its
 * track, both files' being 1: the sound's becomes another (trackIdAt()).
 */
class Mp4Pair {
 public:
  enum class From { kHead, kVideo, kAudio };
  /** A run of the pair's bytes, and where they are. */
  struct Piece {
    qint64 at = 0; /**< In the pair. */
    qint64 length = 0;
    From from = From::kHead;
    qint64 there = 0; /**< In from's own bytes. */
  };

  /**
   * How many of a file's first bytes make its head, as far as start says:
   * more than start holds, read on and ask again; none: not such a file.
   */
  [[nodiscard]] static std::optional<qint64> headLength(QByteArrayView start);
  /**
   * The pair of two files, from their heads (headLength()) and their sizes;
   * none when they can't be put together this way.
   */
  [[nodiscard]] static std::optional<Mp4Pair> make(QByteArrayView video,
                                                   qint64 video_size,
                                                   QByteArrayView audio,
                                                   qint64 audio_size);
  /**
   * Where a piece that starts with start gives its track's number, 4 bytes;
   * -1 when start doesn't reach it (kIdWithin bytes do) or it isn't one.
   */
  [[nodiscard]] static qint64 trackIdAt(QByteArrayView start);
  static constexpr qint64 kIdWithin = 512;

  [[nodiscard]] qint64 size() const { return size_; }
  /** The pair's own bytes, its first ones. */
  [[nodiscard]] const QByteArray& head() const { return head_; }
  /** The sound's track number in the pair, big-endian as in the file. */
  [[nodiscard]] QByteArray audioId() const;
  [[nodiscard]] const std::vector<Piece>& pieces() const { return pieces_; }
  /** The piece at at, which is within size(). */
  [[nodiscard]] const Piece& pieceAt(qint64 at) const;
  /** Where in from's file the pair's reader at at goes on reading it. */
  [[nodiscard]] qint64 thereOf(qint64 at, From from) const;
  /** Where in the pair from's file's byte there is; size() at its end. */
  [[nodiscard]] qint64 atOf(From from, qint64 there) const;

 private:
  QByteArray head_;
  quint32 audio_id_ = 0;
  qint64 size_ = 0;
  std::vector<Piece> pieces_;
};

}  // namespace owl::connection::web

#endif  // MP4PAIR_H
