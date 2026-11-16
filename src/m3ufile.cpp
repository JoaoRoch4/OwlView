// SPDX-License-Identifier: BSD-3-Clause

#include "m3ufile.h"

namespace m3u {

QByteArray write(const Playlist& /*playlist*/) { return {}; }

Parsed parse(const QByteArray& /*bytes*/, const QUrl& /*base*/) { return {}; }

}  // namespace m3u
