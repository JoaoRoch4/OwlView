// SPDX-License-Identifier: BSD-3-Clause

#include "pictureinpicture.h"

#include <QGuiApplication>
#include <algorithm>
#include <cmath>

#include "preferences.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <bit>

#include "addresses.h"
#include "applogcalls.h"
#endif

namespace owl::android::screen {

namespace {

/** Android refuses a shape past 2.39 either way; a hair inside it. */
constexpr double kMostAspect = 2.38;
constexpr int kSettleMs = 60;

/** The one QML made, for Android's word. */
PictureInPicture*& instance() {
  static PictureInPicture* instance = nullptr;
  return instance;
}

#ifdef Q_OS_ANDROID
constexpr char kPipHelper[] = OWL_JNI_CLASS("PictureInPicture");

/** Java's PictureInPicture.changed(), on Android's main thread. */
void onPipChanged(JNIEnv* /*env*/, jclass, jboolean active, jboolean closed) {
  QMetaObject::invokeMethod(
      qApp,
      [active, closed] {
        if (PictureInPicture* pip = instance()) {
          pip->changed(active != JNI_FALSE, closed != JNI_FALSE);
        }
      },
      Qt::QueuedConnection);
}
#endif

bool onThisPhone() {
#ifdef Q_OS_ANDROID
  QJniEnvironment env;
  static const bool registered = [&env] {
    // JNI's void*.
    auto* const changed = std::bit_cast<void*>(&onPipChanged);
    return env.registerNativeMethods(kPipHelper,
                                     {{"changed", "(ZZ)V", changed}});
  }();
  if (!registered) {
    owl::core::applog::warning(owl::core::applog::kAndroid,
                               "picture-in-picture: not registered");
  }
  const bool available = QJniObject::callStaticMethod<jboolean>(
      kPipHelper, "available", "(Landroid/content/Context;)Z",
      QNativeInterface::QAndroidApplication::context().object());
  env.checkAndClearExceptions();
  return registered && available;
#else
  return false;
#endif
}

void tellAndroid([[maybe_unused]] const PictureInPicture::Request& request) {
#ifdef Q_OS_ANDROID
  // It goes on to Android's main thread by itself.
  QJniEnvironment env;
  QJniObject::callStaticMethod<void>(
      kPipHelper, "set", "(Landroid/app/Activity;ZZIIIIII)V",
      QNativeInterface::QAndroidApplication::context().object(),
      static_cast<jboolean>(request.automatic),
      static_cast<jboolean>(request.enter),
      static_cast<jint>(request.shape.width()),
      static_cast<jint>(request.shape.height()),
      static_cast<jint>(request.frame.x()),
      static_cast<jint>(request.frame.y()),
      static_cast<jint>(request.frame.width()),
      static_cast<jint>(request.frame.height()));
  env.checkAndClearExceptions();
#endif
}

}  // namespace

PictureInPicture::PictureInPicture(QObject* parent)
    : PictureInPicture(onThisPhone(), &tellAndroid, parent) {}

PictureInPicture::PictureInPicture(bool available, Teller teller,
                                   QObject* parent)
    : QObject(parent), available_(available), teller_(teller) {
  instance() = this;
  timer_.setSingleShot(true);
  timer_.setInterval(kSettleMs);
  connect(&timer_, &QTimer::timeout, this, &PictureInPicture::tell);
  if (const owl::core::Preferences* prefs =
          owl::core::Preferences::instance()) {
    connect(prefs, &owl::core::Preferences::autoPictureInPictureChanged, this,
            [this] { timer_.start(); });
  }
}

PictureInPicture::~PictureInPicture() {
  if (instance() == this) instance() = nullptr;
}

QSize PictureInPicture::shapeOf(double aspect) {
  constexpr int kUnit = 1000;
  if (aspect <= 0) return {16, 9};
  const double shape = std::clamp(aspect, 1 / kMostAspect, kMostAspect);
  return shape >= 1
             ? QSize(static_cast<int>(std::lround(kUnit * shape)), kUnit)
             : QSize(kUnit, static_cast<int>(std::lround(kUnit / shape)));
}

void PictureInPicture::setReady(bool ready) {
  if (ready == ready_) return;
  ready_ = ready;
  emit readyChanged();
  // At once: the user may be leaving the app right after the play, or have
  // just paused.
  tell();
}

void PictureInPicture::setAspect(double aspect) {
  if (aspect == aspect_) return;
  aspect_ = aspect;
  emit aspectChanged();
  timer_.start();
}

void PictureInPicture::setFrame(const QRectF& frame) {
  if (frame == frame_) return;
  frame_ = frame;
  emit frameChanged();
  // In the small window it is the window's own: no place on the screen.
  if (!active_) timer_.start();
}

PictureInPicture::Request PictureInPicture::request() const {
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  const double pixels = qGuiApp ? qGuiApp->devicePixelRatio() : 1;
  return {
      .automatic = ready_ && (!prefs || prefs->autoPictureInPicture()),
      .enter = false,
      .shape = shapeOf(aspect_),
      .frame =
          QRectF(frame_.topLeft() * pixels, frame_.size() * pixels).toRect()};
}

void PictureInPicture::tell() {
  if (!available_) return;
  const Request now = request();
  if (now == told_) return;
  told_ = now;
  teller_(now);
}

void PictureInPicture::enter() {
  if (!available_ || active_) return;
  Request now = request();
  told_ = now;
  now.enter = true;
  teller_(now);
}

void PictureInPicture::changed(bool active, bool closed) {
  if (active != active_) {
    active_ = active;
    emit activeChanged();
    // Back in the app, the video is somewhere on the screen again.
    if (!active) timer_.start();
  }
  if (closed) emit this->closed();
}

}  // namespace owl::android::screen

#include "moc_pictureinpicture.cpp"  // IWYU pragma: keep
