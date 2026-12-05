// SPDX-License-Identifier: BSD-3-Clause

#ifndef THUMBPROBE_H
#define THUMBPROBE_H

#include <QUrl>

namespace owl::media::thumbs::thumbprobe {

/**
 * Whether ThumbService probes source in the background (want()): only
 * what is read where it lies, a file or a content:// document. A probe
 * over the network took 33 s on the phone (2026-11-18: MediaMetadataRetriever
 * on https://api-cdn.rule34.xxx, without the Referer that host asks for,
 * waiting for its timeout), on the one decoding thread, while the frames on
 * screen waited behind 20 of them. A link's facts come when it plays.
 */
inline bool readsLocally(const QUrl& source) {
  return source.isLocalFile() || source.scheme() == QLatin1String("content");
}

}  // namespace owl::media::thumbs::thumbprobe

#endif  // THUMBPROBE_H
