// SPDX-License-Identifier: BSD-3-Clause

#include "uisounds.h"

#include <QEvent>
#include <QList>
#include <QPointF>
#include <QPointerEvent>
#include <QQuickItem>
#include <QQuickWindow>

#include "applogcalls.h"
#include "categories.h"
#include "preferences.h"

namespace owl::presentation::ui {

UiSounds::UiSounds(QObject* parent) : QObject(parent) {
  click_.setSingleShot(true);
  click_.setInterval(kClickWaitMs);
  connect(&click_, &QTimer::timeout, this, [this] {
    if (play(owl::presentation::sounds::Sound::kClick)) emit clicked();
  });
}

void UiSounds::watch(QQuickWindow* window) {
  // Installed twice, a filter still runs once.
  if (window != nullptr) window->installEventFilter(this);
}

void UiSounds::advance() {
  click_.stop();
  if (play(owl::presentation::sounds::Sound::kAdvance)) emit advanced();
}

void UiSounds::goBack() {
  click_.stop();
  if (play(owl::presentation::sounds::Sound::kBack)) emit wentBack();
}

bool UiSounds::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::MouseButtonPress ||
      event->type() == QEvent::TouchBegin) {
    const auto* window = qobject_cast<QQuickWindow*>(watched);
    const auto* press = static_cast<QPointerEvent*>(event);
    if (window != nullptr && press->pointCount() > 0)
      listen(window->contentItem(),
             press->points().constFirst().scenePosition());
  }
  return QObject::eventFilter(watched, event);
}

void UiSounds::buttonClicked() { click_.start(); }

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

bool UiSounds::play(owl::presentation::sounds::Sound sound) {
  const auto* prefs = owl::core::Preferences::instance();
  if (prefs != nullptr && !prefs->uiSounds()) return false;
  const auto started = sounds_.play(sound);
  if (!started) {
    owl::core::applog::warning(owl::core::applog::kUi, "sounds: {}",
                               started.error());
  }
  return started.has_value();
}

}  // namespace owl::presentation::ui

#include "moc_uisounds.cpp"  // IWYU pragma: keep
