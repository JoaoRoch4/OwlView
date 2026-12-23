// SPDX-License-Identifier: BSD-3-Clause

#include "playerrest.h"

namespace owl::media::playback {

PlayerRest::PlayerRest(QObject* parent) : QObject(parent) {
  timer_.setSingleShot(true);
  timer_.setInterval(kCoveredMs);
  connect(&timer_, &QTimer::timeout, this, [this] {
    // Still covered, paused and holding (decide() stops the wait otherwise).
    rested_ = true;
    emit restNow();
  });
}

void PlayerRest::setShown(bool shown) {
  shown_ = shown;
  decide();
}

void PlayerRest::setForeground(bool foreground) {
  // Hidden then Suspended is one stay away: only a change starts or ends it.
  if (foreground == foreground_) return;
  foreground_ = foreground;
  played_away_ = !foreground && playing_;
  decide();
}

void PlayerRest::setPlaying(bool playing) {
  playing_ = playing;
  if (playing && !foreground_) played_away_ = true;
  decide();
}

void PlayerRest::setHolding(bool holding) {
  holding_ = holding;
  decide();
}

void PlayerRest::woke(bool to_play) {
  rested_ = false;
  if (to_play && !foreground_) played_away_ = true;
  timer_.stop();
}

void PlayerRest::decide() {
  const bool away = !shown_ || !foreground_;
  if (rested_) {
    // What it let go of shows nothing; only coming back matters.
    if (!away) {
      rested_ = false;
      emit wakeNow();
    }
    return;
  }
  if (!away || playing_ || played_away_ || !holding_) {
    timer_.stop();
    return;
  }
  if (!foreground_) {
    // Leaving the screen, at once: ColorOS kills the apps that hold most.
    timer_.stop();
    rested_ = true;
    emit restNow();
    return;
  }
  // Only covered: a moment first, so a glance at the Home costs nothing.
  if (!timer_.isActive()) timer_.start();
}

}  // namespace owl::media::playback

#include "moc_playerrest.cpp"  // IWYU pragma: keep
