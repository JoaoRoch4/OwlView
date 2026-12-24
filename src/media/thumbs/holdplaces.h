// SPDX-License-Identifier: BSD-3-Clause

#ifndef HOLDPLACES_H
#define HOLDPLACES_H

#include <QHash>
#include <QUrl>
#include <QtGlobal>
#include <utility>

namespace owl::media::thumbs {

/**
 * Where the finger left each video it held on its thumbnail, for a minute, as
 * the Image Board Helper's holdResume (the user's AutorTodo: "o video da
 * thumbnail também volta para o começo ... Eu quero um comportamento mais
 * parecido com o que o IBH faz"): held again meanwhile, it plays on from
 * there. The time comes from who asks, in ms.
 */
class HoldPlaces {
 public:
  static constexpr qint64 kLifeMs = qint64{60} * 1000;
  /** A hold that short has nothing worth going back to. */
  static constexpr qint64 kLeastMs = 1000;

  void keep(const QUrl& source, qint64 position_ms, qint64 now) {
    places_.insert(source, {position_ms, now + kLifeMs});
  }
  /** False when it was dropped as too short: an older place then stays. */
  bool keepLifted(const QUrl& source, qint64 position_ms, qint64 now) {
    if (position_ms < kLeastMs) return false;
    keep(source, position_ms, now);
    return true;
  }
  void forget(const QUrl& source) { places_.remove(source); }
  /** -1 for none, or none any more. */
  [[nodiscard]] qint64 at(const QUrl& source, qint64 now) const {
    const auto found = places_.constFind(source);
    return found != places_.cend() && now < found->second ? found->first : -1;
  }
  /** Drops the ones whose minute went; whether any did. */
  bool expire(qint64 now) {
    return places_.removeIf([now](const auto& place) {
      return now >= place.value().second;
    }) > 0;
  }

 private:
  QHash<QUrl, std::pair<qint64, qint64>> places_; /**< The place; until when. */
};

}  // namespace owl::media::thumbs

#endif  // HOLDPLACES_H
