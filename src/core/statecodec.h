// SPDX-License-Identifier: BSD-3-Clause

#ifndef STATECODEC_H
#define STATECODEC_H

#include <owl/serial/serial.h>

#include <QByteArray>
#include <bit>
#include <cstddef>
#include <optional>
#include <rfl/json.hpp>
#include <span>
#include <utility>
#include <vector>

#include "statefile.h"

namespace owl::core {

/**
 * A StateFile's state, read once at start: the `.bin` in MessagePack, or,
 * while no `.bin` exists, the old `.json` the app wrote before 2026-12-12.
 * A field the file lacks keeps its default, one it has and T doesn't is
 * skipped.
 *
 * Nothing on the disk gives std::nullopt. So does a file that isn't T: a
 * `.bin` is then set aside as `<name>.bin.bad` (the next write would
 * replace it with an empty state); an old `.json` is never moved.
 */
template <class T>
std::optional<T> readState(StateFile& file) {
  if (!file.exists()) return std::nullopt;
  const QByteArray bytes = file.load();
  if (file.legacy()) {
    auto read = rfl::json::read<T, rfl::DefaultIfMissing>(bytes.toStdString());
    if (!read) return std::nullopt;
    return std::move(*read);
  }
  auto read = owl::serial::fromBytes<T>(std::as_bytes(
      std::span(bytes.constData(), static_cast<std::size_t>(bytes.size()))));
  if (!read) {
    file.setAside();
    return std::nullopt;
  }
  return std::move(*read);
}

/**
 * The Serializer that writes state as MessagePack: state is moved into it,
 * and turned into bytes on the StateFile's own thread.
 */
template <class T>
StateFile::Serializer writeState(T state) {
  return StateFile::Serializer([state = std::move(state)] {
    const std::vector<std::byte> bytes = owl::serial::toBytes(state);
    return QByteArray(std::bit_cast<const char*>(bytes.data()),
                      static_cast<qsizetype>(bytes.size()));
  });
}

}  // namespace owl::core

#endif  // STATECODEC_H
