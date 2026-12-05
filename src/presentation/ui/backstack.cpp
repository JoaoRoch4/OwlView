// SPDX-License-Identifier: BSD-3-Clause

#include "backstack.h"

namespace owl::presentation::ui {

void BackStack::visit(const BackPlace& place) {
  if (place.root()) {
    places_ = {place};
    emit changed();
    return;
  }
  for (qsizetype i = places_.size() - 1; i >= 0; --i) {
    if (places_[i].sameScreen(place)) {
      places_.resize(i + 1);
      places_[i] = place;
      emit changed();
      return;
    }
  }
  places_.append(place);
  if (places_.size() > kMaxPlaces) places_.removeFirst();
  emit changed();
}

void BackStack::reach(bool player, const QString& home, const QString& panel,
                      const QString& tab) {
  BackPlace place;
  place.player = player;
  if (!player) place.home = home;
  place.panel = panel;
  place.tab = tab;
  visit(place);
}

BackPlace BackStack::back() {
  if (places_.size() > 1) {
    places_.removeLast();
    emit changed();
    return places_.last();
  }
  // A panel alone (the app opened on a video, and nothing reported the
  // player before the drawer opened): the panel closes, its screen stays.
  if (places_.size() == 1 && !places_.first().panel.isEmpty()) {
    places_.first().panel.clear();
    places_.first().tab.clear();
    emit changed();
    return places_.first();
  }
  // Nothing before (the app opened on a video, or the history ran out):
  // Home, on the tab it had.
  BackPlace home;
  for (const BackPlace& place : places_) {
    if (!place.player) home.home = place.home;
  }
  places_ = {home};
  emit changed();
  return home;
}

}  // namespace owl::presentation::ui

#include "moc_backstack.cpp"  // IWYU pragma: keep
