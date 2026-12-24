// SPDX-License-Identifier: BSD-3-Clause

#ifndef BYTERANGES_H
#define BYTERANGES_H

#include <QtTypes>
#include <map>
#include <optional>

namespace owl::connection::web {

/**
 * Which bytes of a file have come, when they come out of order: a video read
 * from the web while it plays (StreamFetch). Pieces that touch are one.
 */
class ByteRanges {
 public:
  /** From start up to, not with, end. */
  struct Range {
    qint64 start = 0;
    qint64 end = 0;
    bool operator==(const Range&) const = default;
  };

  /** The bytes from start up to end are there; none when end <= start. */
  void add(qint64 start, qint64 end);
  /** Where the bytes there from at on end; at itself when it isn't there. */
  [[nodiscard]] qint64 endFrom(qint64 at) const;
  /** The first piece missing from at on, before size; none when all came. */
  [[nodiscard]] std::optional<Range> holeFrom(qint64 at, qint64 size) const;
  /** How many bytes are there. */
  [[nodiscard]] qint64 count() const;

 private:
  std::map<qint64, qint64> ends_; /**< Each piece's end, by its start. */
};

}  // namespace owl::connection::web

#endif  // BYTERANGES_H
