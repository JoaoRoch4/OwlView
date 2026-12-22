// SPDX-License-Identifier: BSD-3-Clause

#include "videocover.h"

namespace owl::media::playback {

void VideoCover::waitFor(const QUrl& thumbnail) { set(thumbnail); }

void VideoCover::frame(bool valid) {
  if (valid) set(QUrl());
}

void VideoCover::clear() { set(QUrl()); }

void VideoCover::set(const QUrl& source) {
  if (source == source_) return;
  source_ = source;
  emit sourceChanged();
}

}  // namespace owl::media::playback

#include "moc_videocover.cpp"  // IWYU pragma: keep
