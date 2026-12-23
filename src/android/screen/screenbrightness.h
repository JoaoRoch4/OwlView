// SPDX-License-Identifier: BSD-3-Clause

#ifndef SCREENBRIGHTNESS_H
#define SCREENBRIGHTNESS_H

#include <qqmlregistration.h>

#include <QObject>

#include "owl/external/qt/async/async.h"

namespace owl::android::screen {

/**
 * The phone's brightness by two fingers up or down on the video (the user,
 * 2026-12-23: "faz o app controlar o brilho do celular", "usa 2 dedos para
 * cima ou para baixo"). It is the app's window that asks for it
 * (ScreenLight.kt): the whole screen at once, with no permission, and the
 * phone's own brightness, automatic or not, is back outside the app or once
 * the user moves Android's slider. Elsewhere nothing shines.
 */
class ScreenBrightness : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  /** From 0 to 1, in even steps to the eye, by hundredths. */
  Q_PROPERTY(double level READ level NOTIFY levelChanged FINAL)

 public:
  /** The screen's light now, from 0 to 1; it may take its time. */
  using Reader = double (*)();
  using Writer = void (*)(double light);

  explicit ScreenBrightness(QObject* parent = nullptr);
  /** reader and writer stand in for Android (the tests). */
  ScreenBrightness(Reader reader, Writer writer, QObject* parent = nullptr);

  double level() const { return level_; }

  /** The fingers are down: what follows counts from the light of now. */
  Q_INVOKABLE void begin();
  /** They are by of the whole range above (or, negative, below) begin(). */
  Q_INVOKABLE void slide(double by);

  /** The eye sees dark steps larger: half the level is a quarter light. */
  static double lightOf(double level) { return level * level; }
  static double levelOf(double light);

 signals:
  void levelChanged();

 private:
  Reader reader_;
  Writer writer_;
  double level_ = 0;
  double start_ = 0;
  double by_ = 0;
  bool started_ = false; /**< start_ is known. */
  int turn_ = 0;         /**< The begin() an answer is for. */
  // Last: destroyed first, it waits for the answer it is out for.
  owl::async::Errand errand_{"brightness"};
};

}  // namespace owl::android::screen

#endif  // SCREENBRIGHTNESS_H
