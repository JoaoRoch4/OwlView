// SPDX-License-Identifier: BSD-3-Clause

#ifndef SCREENLOCK_H
#define SCREENLOCK_H

#include <QObject>

namespace owl::android::app {

/**
 * The phone's own lock asked inside the app: a finger, a face, or its PIN,
 * pattern or password (the user, 2026-12-26: "E tem como para ligar esse modo
 * chamar o PIN ou a digital do Android?"). Android draws the question and
 * says only yes or no (ScreenLock.kt). A phone with no lock has nothing to
 * ask, and neither has a computer: yes, at once.
 */
class ScreenLock : public QObject {
  Q_OBJECT

 public:
  /** What asks; it, or whoever it asks, calls answer() once. */
  using Asker = void (*)();

  /** Asks the phone, or asker when there is one (the tests). */
  explicit ScreenLock(Asker asker, QObject* parent);
  ~ScreenLock() override;
  ScreenLock(const ScreenLock&) = delete;
  ScreenLock& operator=(const ScreenLock&) = delete;

  /** Asks; answered() comes when the user is done with it. */
  void ask();
  /** What the user did, from any thread. */
  static void answer(bool opened);

 signals:
  /** The lock opened, or the user gave up. */
  void answered(bool opened);

 private:
  Asker asker_;
};

}  // namespace owl::android::app

#endif  // SCREENLOCK_H
