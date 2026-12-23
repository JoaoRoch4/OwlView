// SPDX-License-Identifier: BSD-3-Clause

#include "screenbrightness.h"

#include <algorithm>
#include <cmath>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

#include "addresses.h"
#endif

namespace owl::android::screen {

namespace {

#ifdef Q_OS_ANDROID
constexpr char kHelper[] = OWL_JNI_CLASS("ScreenLight");
#endif

double readLight() {
#ifdef Q_OS_ANDROID
  QJniEnvironment env;
  const float light = QJniObject::callStaticMethod<jfloat>(
      kHelper, "now", "(Landroid/app/Activity;)F",
      QNativeInterface::QAndroidApplication::context().object());
  env.checkAndClearExceptions();
  return static_cast<double>(light);
#else
  return 0.25;
#endif
}

void writeLight([[maybe_unused]] double light) {
#ifdef Q_OS_ANDROID
  // It goes on to Android's main thread by itself.
  QJniEnvironment env;
  QJniObject::callStaticMethod<void>(
      kHelper, "set", "(Landroid/app/Activity;F)V",
      QNativeInterface::QAndroidApplication::context().object(),
      static_cast<jfloat>(light));
  env.checkAndClearExceptions();
#endif
}

}  // namespace

ScreenBrightness::ScreenBrightness(QObject* parent)
    : ScreenBrightness(&readLight, &writeLight, parent) {}

ScreenBrightness::ScreenBrightness(Reader reader, Writer writer,
                                   QObject* parent)
    : QObject(parent), reader_(reader), writer_(writer) {}

double ScreenBrightness::levelOf(double light) {
  return std::sqrt(std::clamp(light, 0.0, 1.0));
}

void ScreenBrightness::begin() {
  started_ = false;
  by_ = 0;
  owl::external::qt::async::run(errand_, this, reader_,
                                [this, turn = ++turn_](double light) {
                                  if (turn != turn_) return;
                                  start_ = levelOf(light);
                                  level_ = start_;
                                  started_ = true;
                                  // The fingers didn't wait for Android.
                                  slide(by_);
                                });
}

void ScreenBrightness::slide(double by) {
  by_ = by;
  if (!started_ || by == 0) return;
  const double level =
      std::round(std::clamp(start_ + by, 0.0, 1.0) * 100) / 100;
  if (level == level_) return;
  level_ = level;
  writer_(lightOf(level));
  emit levelChanged();
}

}  // namespace owl::android::screen

#include "moc_screenbrightness.cpp"  // IWYU pragma: keep
