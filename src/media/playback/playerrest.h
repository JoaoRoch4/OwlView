// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLAYERREST_H
#define PLAYERREST_H

#include <QObject>
#include <QTimer>

namespace owl::media::playback {

/**
 * When the player lets go of its media and when it loads it back (the
 * user, 2026-12-14: "faz o player liberar a memória quando o video perder
 * o foco ou for pro background"). Paused (or stopped) with something
 * loaded, it rests at once when the app leaves the screen, and
 * kCoveredMs after the Home covers the player; playing, or gone to the
 * background playing (the user: "Isso nao pode em audios ou se o app for
 * pra background tocando"), it never does: that stay keeps it even paused
 * from the notification. Audio alone never counts as holding
 * (PlayerSession::updateHolding). Back on screen and in the foreground, it
 * wakes. PlayerSession obeys: restNow() notes the place and empties the
 * player, wakeNow() loads the entry paused at it. The notification stays
 * through the rest (PlayerSession::updateNotification).
 */
class PlayerRest : public QObject {
  Q_OBJECT

 public:
  /** How long the Home covers the player before its media goes. */
  static constexpr int kCoveredMs = 5000;

  explicit PlayerRest(QObject* parent = nullptr);

  /** The player is on screen (no Home over it). */
  void setShown(bool shown);
  /** The app is in the foreground (not hidden nor suspended). */
  void setForeground(bool foreground);
  void setPlaying(bool playing);
  /** Something is loaded: a video, a picture, a link. */
  void setHolding(bool holding);
  /** Tests: a shorter wait than kCoveredMs. */
  void setCoveredDelay(int ms) { timer_.setInterval(ms); }
  /**
   * The session loads the media itself, to_play or only to be there. To
   * play in the background (the notification's play), it is kept as if it
   * played already: it is loaded a moment before.
   */
  void woke(bool to_play);
  bool rested() const { return rested_; }

 signals:
  /** Let go of the media now, its place noted. */
  void restNow();
  /** Load the media back, paused at its place. */
  void wakeNow();

 private:
  /** Rests, waits, wakes or does nothing, by what it now knows. */
  void decide();

  QTimer timer_; /**< The covered player's wait. */
  bool shown_ = true;
  bool foreground_ = true;
  bool playing_ = false;
  bool holding_ = false;
  bool rested_ = false;
  /**
   * It played while the app was away: kept until the app comes back, even
   * paused (the notification plays it again).
   */
  bool played_away_ = false;
};

}  // namespace owl::media::playback

#endif  // PLAYERREST_H
