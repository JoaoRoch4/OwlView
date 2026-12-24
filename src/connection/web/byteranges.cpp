// SPDX-License-Identifier: BSD-3-Clause

#include "byteranges.h"

#include <algorithm>
#include <iterator>

namespace owl::connection::web {

void ByteRanges::add(qint64 start, qint64 end) {
  if (end <= start) return;
  auto next = ends_.upper_bound(start);
  if (next != ends_.begin()) {
    const auto before = std::prev(next);
    if (before->second >= start) {
      start = before->first;
      end = std::max(end, before->second);
      next = ends_.erase(before);
    }
  }
  while (next != ends_.end() && next->first <= end) {
    end = std::max(end, next->second);
    next = ends_.erase(next);
  }
  ends_.emplace(start, end);
}

qint64 ByteRanges::endFrom(qint64 at) const {
  const auto next = ends_.upper_bound(at);
  if (next == ends_.begin()) return at;
  return std::max(at, std::prev(next)->second);
}

std::optional<ByteRanges::Range> ByteRanges::holeFrom(qint64 at,
                                                      qint64 size) const {
  const qint64 start = endFrom(at);
  if (start >= size) return std::nullopt;
  const auto next = ends_.upper_bound(start);
  return Range{start, next == ends_.end() ? size : std::min(next->first, size)};
}

qint64 ByteRanges::count() const {
  qint64 sum = 0;
  for (const auto& [start, end] : ends_) sum += end - start;
  return sum;
}

}  // namespace owl::connection::web
