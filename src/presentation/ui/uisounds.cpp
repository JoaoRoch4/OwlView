// SPDX-License-Identifier: BSD-3-Clause

#include "uisounds.h"

#include <QEvent>
#include <QList>
#include <QPointF>
#include <QPointerEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <string_view>

#include "applogcalls.h"
#include "categories.h"
#include "drawwindows.h"
#include "preferences.h"

namespace owl::presentation::ui {

UiSounds::UiSounds(QObject* parent)
    : QObject(parent), sounds_([](Sound, std::string_view error) {
        // On the sounds' thread, where the log may be written too.
        if (!error.empty())
          owl::core::applog::warning(owl::core::applog::kUi, "sounds: {}",
                                     error);
      }) {
  waiting_.setSingleShot(true);
  waiting_.setInterval(kWaitMs);
  connect(&waiting_, &QTimer::timeout, this, [this] {
    if (sounds(waiting_for_)) start(waiting_for_);
  });
}

void UiSounds::watch(QQuickWindow* window) {
  // Installed twice, a filter still runs once.
  if (window != nullptr) window->installEventFilter(this);
  connect(owl::presentation::style::Modals::instance(),
          &owl::presentation::style::Modals::openChanged, this,
          &UiSounds::modalsChanged, Qt::UniqueConnection);
}

void UiSounds::play(Situation situation) {
  if (!sounds(situation)) return;
  waiting_.stop();
  since_played_.start();
  start(situation);
}

bool UiSounds::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::MouseButtonPress ||
      event->type() == QEvent::TouchBegin) {
    since_played_.invalidate();
    const auto* window = qobject_cast<QQuickWindow*>(watched);
    const auto* press = static_cast<QPointerEvent*>(event);
    if (window != nullptr && press->pointCount() > 0)
      listen(window->contentItem(),
             press->points().constFirst().scenePosition());
  }
  return QObject::eventFilter(watched, event);
}

void UiSounds::buttonClicked() {
  // The menu it opened says more than its click.
  if (!waiting_.isActive()) wait(Click);
}

void UiSounds::modalsChanged() {
  if (owl::presentation::style::Modals::instance()->open()) wait(Menu);
}

void UiSounds::listen(QQuickItem* item, QPointF scene_at) {
  if (!item->isVisible() || !item->isEnabled()) return;
  const bool under = item->contains(item->mapFromScene(scene_at));
  // Controls' buttons have no public C++ class: by name, and their signal by
  // its text.
  if (under && item->inherits("QQuickAbstractButton")) {
    connect(item, SIGNAL(clicked()), this, SLOT(buttonClicked()),
            Qt::UniqueConnection);
  }
  // A child may lie outside its parent, unless the parent clips it.
  if (item->clip() && !under) return;
  const QList<QQuickItem*> children = item->childItems();
  for (QQuickItem* child : children) listen(child, scene_at);
}

bool UiSounds::sounds(Situation situation) const {
  const auto* prefs = owl::core::Preferences::instance();
  // None in privacy mode (the user, 2026-12-27: "não pode ter áudio nesse
  // modo"); they come back with it off, the uiSounds setting as it was.
  return (prefs == nullptr || (prefs->uiSounds() && !prefs->blurThumbs())) &&
         sounds_.has(static_cast<Sound>(situation));
}

void UiSounds::wait(Situation situation) {
  if (!sounds_.has(static_cast<Sound>(situation))) return;
  // What the tap did may have sounded before its click was heard of.
  if (since_played_.isValid() && !since_played_.hasExpired(kWaitMs)) return;
  waiting_for_ = situation;
  waiting_.start();
}

void UiSounds::start(Situation situation) {
  if (sounds_.play(static_cast<Sound>(situation))) emit played(situation);
}

}  // namespace owl::presentation::ui

#include "moc_uisounds.cpp"  // IWYU pragma: keep
