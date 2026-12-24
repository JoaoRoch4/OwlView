// SPDX-License-Identifier: BSD-3-Clause

#include "camerahole.h"

#include <type_traits>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QGuiApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace owl::android::screen {

// Else QML has no such singleton, and says so only when it is asked for.
static_assert(std::is_default_constructible_v<CameraHole>);

#ifdef Q_OS_ANDROID

namespace {

/** The hole at the screen's top, in the phone's own pixels. */
QRectF readTop() {
  QJniEnvironment env;
  const QJniObject activity(
      QNativeInterface::QAndroidApplication::context().object());
  QRectF top;
  const QJniObject display =
      activity.callObjectMethod("getDisplay", "()Landroid/view/Display;");
  if (display.isValid()) {
    const QJniObject cutout =
        display.callObjectMethod("getCutout", "()Landroid/view/DisplayCutout;");
    if (cutout.isValid()) {
      const QJniObject rect = cutout.callObjectMethod(
          "getBoundingRectTop", "()Landroid/graphics/Rect;");
      if (rect.isValid()) {
        const int left = rect.getField<jint>("left");
        const int up = rect.getField<jint>("top");
        top = QRectF(left, up, rect.getField<jint>("right") - left,
                     rect.getField<jint>("bottom") - up);
      }
    }
  }
  env.checkAndClearExceptions();
  return top;
}

}  // namespace

#endif

void CameraHole::setTop(const QRectF& top) {
  if (top == top_) return;
  top_ = top;
  emit topChanged();
}

void CameraHole::refresh() {
#ifdef Q_OS_ANDROID
  owl::external::qt::async::run(errand_, this, &readTop, [this](QRectF top) {
    const qreal ratio = qGuiApp->devicePixelRatio();
    setTop(QRectF(top.x() / ratio, top.y() / ratio, top.width() / ratio,
                  top.height() / ratio));
  });
#endif
}

}  // namespace owl::android::screen

#include "moc_camerahole.cpp"  // IWYU pragma: keep
