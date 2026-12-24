// SPDX-License-Identifier: BSD-3-Clause

#include "aheadplan.h"

#include <algorithm>
#include <utility>

namespace owl::media::thumbs {

void AheadPlan::setGallery(std::vector<Item> gallery) {
  std::vector<bool> given(gallery.size(), false);
  QHash<QUrl, std::size_t> places;
  places.reserve(static_cast<qsizetype>(gallery.size()));
  for (std::size_t i = 0; i < gallery.size(); ++i) {
    places.insert(gallery[i].source, i);
    const auto before = places_.constFind(gallery[i].source);
    if (before != places_.cend()) given[i] = given_[*before];
  }
  const QUrl last =
      around_ < gallery_.size() ? gallery_[around_].source : QUrl();
  around_ = places.value(last, 0);
  gallery_ = std::move(gallery);
  given_ = std::move(given);
  places_ = std::move(places);
}

void AheadPlan::seen(const QUrl& source) {
  if (const auto at = places_.constFind(source); at != places_.cend()) {
    around_ = *at;
  }
}

QUrl AheadPlan::take(bool video) {
  const auto fits = [&](std::size_t at) {
    return !given_[at] && gallery_[at].video == video;
  };
  const auto give = [&](std::size_t at) {
    given_[at] = true;
    return gallery_[at].source;
  };
  for (std::size_t away = 0; away < gallery_.size(); ++away) {
    if (const std::size_t after = around_ + away;
        after < gallery_.size() && fits(after)) {
      return give(after);
    }
    if (away <= around_ && fits(around_ - away)) return give(around_ - away);
  }
  return {};
}

void AheadPlan::giveBack(const QUrl& source) {
  if (const auto at = places_.constFind(source); at != places_.cend()) {
    given_[*at] = false;
  }
}

std::vector<QUrl> AheadPlan::sources() const {
  std::vector<QUrl> all;
  all.reserve(gallery_.size());
  for (const Item& item : gallery_) all.push_back(item.source);
  return all;
}

void AheadPlan::restart() { given_.assign(gallery_.size(), false); }

std::optional<std::chrono::milliseconds> aheadWait(
    const AheadConditions& conditions) {
  if (conditions.work_waiting || conditions.playing || !conditions.quick ||
      conditions.pages_waiting >= kAheadPagesWaiting) {
    return std::nullopt;
  }
  if (!conditions.on_screen && conditions.stopped_off_screen) {
    return std::nullopt;
  }
  if (!conditions.bytes || *conditions.bytes >= conditions.most_bytes) {
    return std::nullopt;
  }
  const auto quiet = kAheadQuiet - conditions.since_asked;
  return std::max({quiet, conditions.rest, std::chrono::milliseconds{0}});
}

}  // namespace owl::media::thumbs
