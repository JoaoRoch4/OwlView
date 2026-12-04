// SPDX-License-Identifier: BSD-3-Clause

#include "screenrate.h"

#include "framepacing.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

#include "addresses.h"
#endif

namespace owl::media::playback {

namespace {

#ifdef Q_OS_ANDROID
constexpr char kRate[] = OWL_JNI_CLASS("RefreshRate");
#endif

/** The display's refresh rates at its resolution; none off Android. */
QList<double> displayRates() {
  QList<double> rates;
#ifdef Q_OS_ANDROID
  QJniEnvironment env;
  const QJniObject array = QJniObject::callStaticObjectMethod(
      kRate, "refreshRates", "(Landroid/app/Activity;)[F",
      QNativeInterface::QAndroidApplication::context().object());
  if (env.checkAndClearExceptions() || !array.isValid()) return rates;
  const auto floats = array.object<jfloatArray>();
  const jsize count = env->GetArrayLength(floats);
  QList<jfloat> values(count);
  env->GetFloatArrayRegion(floats, 0, count, values.data());
  for (const jfloat value : values) rates.append(value);
#endif
  return rates;
}

}  // namespace

ScreenRate::ScreenRate(QObject* parent)
    : QObject(parent), rates_(displayRates()) {}

void ScreenRate::setVideoFps(double fps) {
  if (fps == video_fps_) return;
  video_fps_ = fps;
  emit videoFpsChanged();
  update();
}

void ScreenRate::setVideoAlone(bool alone) {
  if (alone == video_alone_) return;
  video_alone_ = alone;
  emit videoAloneChanged();
  update();
}

void ScreenRate::setPreviewFps(double fps) {
  if (fps == preview_fps_) return;
  preview_fps_ = fps;
  emit previewFpsChanged();
  update();
}

void ScreenRate::update() {
  const double rate = framepacing::screenRateFor(video_fps_, video_alone_,
                                                 preview_fps_, rates_);
  if (rate == rate_) return;
  rate_ = rate;
#ifdef Q_OS_ANDROID
  QJniEnvironment env;
  QJniObject::callStaticMethod<void>(
      kRate, "setRefreshRate", "(Landroid/app/Activity;F)V",
      QNativeInterface::QAndroidApplication::context().object(),
      static_cast<jfloat>(rate));
  env.checkAndClearExceptions();
#endif
  emit rateChanged();
}

}  // namespace owl::media::playback

#include "moc_screenrate.cpp"  // IWYU pragma: keep
