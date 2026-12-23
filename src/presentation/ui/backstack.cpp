// SPDX-License-Identifier: BSD-3-Clause

#include "backstack.h"

#include <algorithm>
#include <iterator>

namespace owl::presentation::ui {

void BackStack::visit(const BackPlace& place) {
  if (place.root()) {
    const bool before = !atRoot();
    places_ = {place};
    emit changed();
    if (before) emit wentBack();
    return;
  }
  for (qsizetype i = places_.size() - 1; i >= 0; --i) {
    if (places_[i].sameScreen(place)) {
      const bool before = i + 1 < places_.size();
      places_.resize(i + 1);
      places_[i] = place;
      emit changed();
      if (before) emit wentBack();
      return;
    }
  }
  // The first place is where the app starts, not a step.
  const bool step = !places_.isEmpty();
  places_.append(place);
  if (places_.size() > kMaxPlaces) places_.removeFirst();
  emit changed();
  if (step) emit advanced();
}

void BackStack::reach(bool player, const QString& home, const QString& folder,
                      bool searching, const QString& search, qreal scroll,
                      const QString& panel, const QString& tab) {
  BackPlace place;
  place.player = player;
  if (!player) {
    place.home = home;
    place.folder = folder;
    place.searching = searching;
    if (searching) place.search = search;
    place.scroll = scroll;
  }
  place.panel = panel;
  place.tab = tab;
  visit(place);
}

void BackStack::keepScroll(const QString& home, const QString& folder,
                           bool searching, qreal scroll) {
  // No changed(): the depth stays, and a list scrolls many times a second.
  if (!places_.isEmpty() && places_.last().sameList(home, folder, searching))
    places_.last().scroll = scroll;
}

BackPlace BackStack::startOver() {
  BackPlace home;
  home.home = BackPlace::kRootTab;
  const bool before = !atRoot();
  places_ = {home};
  emit changed();
  if (before) emit wentBack();
  return home;
}

BackPlace BackStack::leavePlayer() {
  const qsizetype size = places_.size();
  const auto kept = std::ranges::find_if_not(places_.crbegin(), places_.crend(),
                                             &BackPlace::player);
  if (kept == places_.crend()) return startOver();
  places_.resize(std::distance(kept, places_.crend()));
  emit changed();
  if (places_.size() < size) emit wentBack();
  return places_.last();
}

BackPlace BackStack::back() {
  if (places_.size() > 1) {
    places_.removeLast();
    emit changed();
    emit wentBack();
    return places_.last();
  }
  // A panel alone (the app opened on a video, and nothing reported the
  // player before the drawer opened): the panel closes, its screen stays.
  if (places_.size() == 1 && !places_.first().panel.isEmpty()) {
    places_.first().panel.clear();
    places_.first().tab.clear();
    emit changed();
    emit wentBack();
    return places_.first();
  }
  // Nothing before (the app opened on a video, or the history ran out):
  // For you, where the next Back lets the app go.
  return startOver();
}

}  // namespace owl::presentation::ui

#include "moc_backstack.cpp"  // IWYU pragma: keep
