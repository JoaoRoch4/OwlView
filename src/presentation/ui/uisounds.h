// SPDX-License-Identifier: BSD-3-Clause

#ifndef UISOUNDS_H
#define UISOUNDS_H

#include <qqmlregistration.h>

#include <QElapsedTimer>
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
 * navegação", "cria várias pastas para várias situações para colocar um
 * som"), while Settings → Appearance → Sounds is on. The sounds themselves
 * are in libsounds.a (src/presentation/sounds/, whose README.md says when
 * each one plays); a situation whose folder is empty is silent.
 *
 * No button names its click, nor a menu its opening: watch() looks at every
 * touch that begins in the window, and listens to the buttons under it from
 * then on. Only their own clicked() sounds, so a drag, a hold or a button
 * that is covered doesn't.
 */
class UiSounds : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

  using Sound = owl::presentation::sounds::Sound;

 public:
  /** libsounds.a's Sound, by name in QML. */
  enum Situation {
    Advance = static_cast<int>(Sound::kAdvance),
    Back = static_cast<int>(Sound::kBack),
    Click = static_cast<int>(Sound::kClick),
    Menu = static_cast<int>(Sound::kMenu),
    SwitchOn = static_cast<int>(Sound::kSwitchOn),
    SwitchOff = static_cast<int>(Sound::kSwitchOff),
    Downloaded = static_cast<int>(Sound::kDownloaded),
    Converted = static_cast<int>(Sound::kConverted),
    Removed = static_cast<int>(Sound::kRemoved),
    Failed = static_cast<int>(Sound::kFailed),
    Start = static_cast<int>(Sound::kStart),
  };
  Q_ENUM(Situation)

  /**
   * How long a click or a menu waits for what else the same tap does: a step,
   * a switch or an error within it sounds alone. Too short to hear as a
   * delay.
   */
  static constexpr int kWaitMs = 40;

  explicit UiSounds(QObject* parent = nullptr);

  /** The buttons of window and the app's menus sound from now on. */
  Q_INVOKABLE void watch(QQuickWindow* window);
  /** It happened: its sound, at once. */
  Q_INVOKABLE void play(owl::presentation::ui::UiSounds::Situation situation);

  bool eventFilter(QObject* watched, QEvent* event) override;

 signals:
  /** A sound was handed to the sounds' thread. */
  void played(owl::presentation::ui::UiSounds::Situation situation);

 private slots:
  /** A button under a touch was clicked. */
  void buttonClicked();
  /** The first menu or dialog opened, or the last one closed. */
  void modalsChanged();

 private:
  /** Listens to the buttons at scene_at, item and below. */
  void listen(QQuickItem* item, QPointF scene_at);
  /** Whether it may sound: the setting, and a file for it. */
  bool sounds(Situation situation) const;
  /** Sounds in kWaitMs, unless something of its own does. */
  void wait(Situation situation);
  void start(Situation situation);

  owl::presentation::sounds::Sounds sounds_;
  QTimer waiting_;
  Situation waiting_for_ = Click;
  /** Since a sound that didn't wait; not valid once another touch began. */
  QElapsedTimer since_played_;
};

}  // namespace owl::presentation::ui

#endif  // UISOUNDS_H
