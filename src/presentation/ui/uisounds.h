// SPDX-License-Identifier: BSD-3-Clause

#ifndef UISOUNDS_H
#define UISOUNDS_H

#include <qqmlregistration.h>

#include <QObject>
#include <QTimer>

#include "sounds.h"

class QEvent;
class QPointF;
class QQuickItem;
class QQuickWindow;

namespace owl::presentation::ui {

/**
 * The interface's sounds (the user, 2026-12-23: "toca ao avançar na
 * navegação", "Esse para um clique", "Esse pra voltar"), while Settings →
 * Appearance → Sounds is on. The sounds themselves are in libsounds.a
 * (src/presentation/sounds/).
 *
 * No button names its click: watch() looks at every touch that begins in the
 * window, and listens to the buttons under it from then on. Only their own
 * clicked() sounds, so a drag, a hold or a button that is covered doesn't.
 */
class UiSounds : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  /**
   * How long a click waits for the place its button leads to: a step
   * forward or back within it sounds alone. Too short to hear as a delay.
   */
  static constexpr int kClickWaitMs = 40;

  explicit UiSounds(QObject* parent = nullptr);

  /** Every button of window clicks from now on. */
  Q_INVOKABLE void watch(QQuickWindow* window);
  /** The app went forward to a new place (BackStack::advanced). */
  Q_INVOKABLE void advance();
  /** The app went back to a place before (BackStack::wentBack). */
  Q_INVOKABLE void goBack();

  bool eventFilter(QObject* watched, QEvent* event) override;

 signals:
  /** The step forward's sound started. */
  void advanced();
  /** The sound of going back started. */
  void wentBack();
  /** The click's sound started. */
  void clicked();

 private slots:
  /** A button under a touch was clicked. */
  void buttonClicked();

 private:
  /** Listens to the buttons at scene_at, item and below. */
  void listen(QQuickItem* item, QPointF scene_at);
  /** Starts sound, if the settings let it; whether it did. */
  bool play(owl::presentation::sounds::Sound sound);

  owl::presentation::sounds::Sounds sounds_;
  QTimer click_; /**< The click that waits. */
};

}  // namespace owl::presentation::ui

#endif  // UISOUNDS_H
