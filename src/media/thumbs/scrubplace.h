// SPDX-License-Identifier: BSD-3-Clause

#ifndef SCRUBPLACE_H
#define SCRUBPLACE_H

#include <QString>
#include <QtGlobal>
#include <optional>

namespace owl::media::thumbs {

/**
 * Where a video scrubbed on its thumbnail starts (the user's request of
 * 2026-11-18: "iniciando o vídeo no momento do scrub", "salvando a posição
 * aparecendo um botão de voltar"). The finger lifted after a rub keeps the
 * place it reached (keep()); played soon after, that video starts there,
 * once, and the player offers the way back to the position it had saved
 * (take()'s back_to). Only the newest scrub counts, for kLifeMs: a video
 * played much later starts where it was saved. Keys are PlayerSession's
 * (the source's), times in ms; now is the caller's clock.
 */
class ScrubPlace {
 public:
  static constexpr qint64 kLifeMs = qint64{5} * 60 * 1000;
  /** Saved and scrubbed this close: nothing to go back to. */
  static constexpr qint64 kNearMs = 2000;

  struct Start {
    qint64 at = 0;       /**< Where the video starts. */
    qint64 back_to = -1; /**< The saved position to offer; -1 for none. */
  };

  void keep(const QString& key, qint64 position_ms, qint64 now_ms) {
    key_ = key;
    position_ms_ = position_ms;
    kept_at_ms_ = now_ms;
  }

  /**
   * key's start when it was the last scrubbed (and not long ago), used up;
   * none otherwise, and the video starts at saved_ms as before.
   */
  std::optional<Start> take(const QString& key, qint64 saved_ms,
                            qint64 now_ms) {
    if (key_.isEmpty() || key != key_) return std::nullopt;
    key_.clear();
    if (now_ms - kept_at_ms_ > kLifeMs) return std::nullopt;
    const qint64 apart = saved_ms > position_ms_ ? saved_ms - position_ms_
                                                 : position_ms_ - saved_ms;
    return Start{position_ms_, apart > kNearMs ? saved_ms : -1};
  }

  /** The last scrubbed key, empty once taken (the log's). */
  const QString& pending() const { return key_; }

 private:
  QString key_; /**< The last scrubbed; empty once taken. */
  qint64 position_ms_ = 0;
  qint64 kept_at_ms_ = 0;
};

}  // namespace owl::media::thumbs

#endif  // SCRUBPLACE_H
