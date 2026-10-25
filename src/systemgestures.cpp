// SPDX-License-Identifier: BSD-3-Clause

#include "systemgestures.h"

#include <QGuiApplication>
#include <QScreen>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

void SystemGestures::excludeSideBands(qreal top, qreal height, qreal width) {
#ifdef Q_OS_ANDROID
  if (QNativeInterface::QAndroidApplication::sdkVersion() < 29) return;
  // The view wants pixels.
  const qreal ratio = qGuiApp->primaryScreen()->devicePixelRatio();
  const jint y = static_cast<jint>(top * ratio);
  const jint bottom = static_cast<jint>((top + height) * ratio);
  const jint edge = static_cast<jint>(width * ratio);
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([y, bottom,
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
    for (const jint left : {static_cast<jint>(0), (view_width - edge)}) {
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
  Q_UNUSED(height)
  Q_UNUSED(width)
#endif
}

#include "moc_systemgestures.cpp"  // IWYU pragma: keep
