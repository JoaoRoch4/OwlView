// SPDX-License-Identifier: BSD-3-Clause

#include "systemgestures.h"

#include <QGuiApplication>
#include <QScreen>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <array>
#include <utility>
#endif

namespace owl::android::screen {

void SystemGestures::excludeSideBands(qreal top, qreal left_height,
                                      qreal right_height, qreal width) {
#ifdef Q_OS_ANDROID
  if (QNativeInterface::QAndroidApplication::sdkVersion() < 29) return;
  // The view wants pixels.
  const qreal ratio = qGuiApp->primaryScreen()->devicePixelRatio();
  const jint y = static_cast<jint>(top * ratio);
  const jint left_bottom = static_cast<jint>((top + left_height) * ratio);
  const jint right_bottom = static_cast<jint>((top + right_height) * ratio);
  const jint edge = static_cast<jint>(width * ratio);
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([y, left_bottom,
                                                                 right_bottom,
                                                                 edge] {
    QJniEnvironment env;
    const QJniObject window =
        QJniObject(QNativeInterface::QAndroidApplication::context().object())
            .callObjectMethod("getWindow", "()Landroid/view/Window;");
    const QJniObject view =
        window.callObjectMethod("getDecorView", "()Landroid/view/View;");
    if (!view.isValid()) return;
    const jint view_width = view.callMethod<jint>("getWidth");
    QJniObject rects("java/util/ArrayList");
    const std::array<std::pair<jint, jint>, 2> bands{
        {{0, left_bottom}, {view_width - edge, right_bottom}}};
    for (const auto& [left, bottom] : bands) {
      if (bottom <= y) continue;
      const QJniObject rect("android/graphics/Rect", "(IIII)V", left, y,
                            (left + edge), bottom);
      rects.callMethod<jboolean>("add", "(Ljava/lang/Object;)Z", rect.object());
    }
    view.callMethod<void>("setSystemGestureExclusionRects",
                          "(Ljava/util/List;)V", rects.object());
    env.checkAndClearExceptions();
  });
#else
  Q_UNUSED(top)
  Q_UNUSED(left_height)
  Q_UNUSED(right_height)
  Q_UNUSED(width)
#endif
}

}  // namespace owl::android::screen

#include "moc_systemgestures.cpp"  // IWYU pragma: keep
