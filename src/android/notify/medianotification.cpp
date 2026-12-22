// SPDX-License-Identifier: BSD-3-Clause

#include "medianotification.h"

#include <QElapsedTimer>

#include "notifications.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QPointer>
#include <bit>

#include "addresses.h"
#endif

namespace owl::android::notify {

namespace {

#ifdef Q_OS_ANDROID

/** android/src/com/rocha/owlview/PlaybackService.kt. */
constexpr char kService[] = OWL_JNI_CLASS("PlaybackService");
/** Its command() values. */
constexpr int kPlay = 1;
constexpr int kPause = 2;
constexpr int kNext = 3;
constexpr int kPrevious = 4;
constexpr int kStop = 5;

/** The one the controls reach (the app has one PlayerSession). */
QPointer<MediaNotification> g_instance;

QJniObject context() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object());
}

/**
 * Java's PlaybackService.command(int), on Android's main thread: posted to
 * Qt's.
 */
void onCommand(JNIEnv*, jclass, jint what) {
  QMetaObject::invokeMethod(
      qApp,
      [what] {
        MediaNotification* notification = g_instance;
        if (!notification) return;
        switch (what) {
          case kPlay:
            emit notification->playRequested();
            break;
          case kPause:
            emit notification->pauseRequested();
            break;
          case kNext:
            emit notification->nextRequested();
            break;
          case kPrevious:
            emit notification->previousRequested();
            break;
          case kStop:
            emit notification->stopRequested();
            break;
          default:
            break;
        }
      },
      Qt::QueuedConnection);
}

/** Java's PlaybackService.seekTo(long). */
void onSeekTo(JNIEnv*, jclass, jlong position_ms) {
  QMetaObject::invokeMethod(
      qApp,
      [position_ms] {
        if (MediaNotification* notification = g_instance) {
          emit notification->seekRequested(position_ms);
        }
      },
      Qt::QueuedConnection);
}

#endif

}  // namespace

MediaNotification::MediaNotification(QObject* parent) : QObject(parent) {
#ifdef Q_OS_ANDROID
  g_instance = this;
  static const bool registered = [] {
    QJniEnvironment env;
    // JNI's void*.
    auto* const command = std::bit_cast<void*>(&onCommand);
    // JNI's void*.
    auto* const seek = std::bit_cast<void*>(&onSeekTo);
    return env.registerNativeMethods(
        kService, {{"command", "(I)V", command}, {"seekTo", "(J)V", seek}});
  }();
  Q_UNUSED(registered)
#endif
}

MediaNotification::~MediaNotification() { hide(); }

void MediaNotification::show(const QString& title, const QString& artist,
                             const QByteArray& art, bool playing,
                             qint64 position_ms, qint64 duration_ms,
                             double speed) {
  if (playing) askOnce();
  shown_ = true;
  QElapsedTimer asked;
  asked.start();
  calls_.post(
      [title, artist, art, playing, position_ms, duration_ms, speed, asked] {
#ifdef Q_OS_ANDROID
        // Android counts the position on from this call, not from the asking.
        const double late =
            playing ? static_cast<double>(asked.elapsed()) * speed : 0.0;
        const qint64 now_ms = position_ms + static_cast<qint64>(late);
        // The picture as a Java byte[]; a local reference, dropped after the
        // call
        QJniEnvironment env;
        const auto size = static_cast<jsize>(art.size());
        jbyteArray picture = env->NewByteArray(size);
        // jbyte is a signed char: the same size as QByteArray's chars
        env->SetByteArrayRegion(picture, 0, size,
                                std::bit_cast<const jbyte*>(art.constData()));
        QJniObject::callStaticMethod<void>(
            kService, "show",
            "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;"
            "[BZJJF)V",
            context().object(), QJniObject::fromString(title).object<jstring>(),
            QJniObject::fromString(artist).object<jstring>(), picture,
            static_cast<jboolean>(playing), static_cast<jlong>(now_ms),
            static_cast<jlong>(duration_ms), static_cast<jfloat>(speed));
        env->DeleteLocalRef(picture);
#else
        Q_UNUSED(title)
        Q_UNUSED(artist)
        Q_UNUSED(art)
        Q_UNUSED(playing)
        Q_UNUSED(position_ms)
        Q_UNUSED(duration_ms)
        Q_UNUSED(speed)
        Q_UNUSED(asked)
#endif
      });
}

void MediaNotification::hide() {
  if (!shown_) return;
  shown_ = false;
  calls_.post([] {
#ifdef Q_OS_ANDROID
    QJniObject::callStaticMethod<void>(
        kService, "hide", "(Landroid/content/Context;)V", context().object());
#endif
  });
}

void MediaNotification::askOnce() {
  if (asked_) return;
  asked_ = true;
  // Android 13+: the notification shows only with this granted. Battery
  // optimization is asked at start now (AppAccess.kt).
  askForNotifications();
}

}  // namespace owl::android::notify

#include "moc_medianotification.cpp"  // IWYU pragma: keep
