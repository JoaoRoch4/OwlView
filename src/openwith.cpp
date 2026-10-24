// SPDX-License-Identifier: BSD-3-Clause

#include "openwith.h"

#include <QFileInfo>
#include <QPointer>
#include <QRegularExpression>
#include <QString>

#include "filebrowser.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QMetaObject>
#endif

namespace {

// The one instance (QML's singleton), for the intents Java passes on. Only
// read and written on the main thread.
QPointer<OpenWith> instance;

#ifdef Q_OS_ANDROID

// android/src/com/example/qtmediaplayer/PlayerActivity.java.
constexpr char kActivity[] = "com/example/qtmediaplayer/PlayerActivity";

QJniObject context() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object());
}

// The file a MediaStore URI stands for: its _data column, the path, which
// Android still fills for an app with "All files access".
QString mediaStorePath(const QUrl& url) {
  QJniEnvironment env;
  const QJniObject uri = QJniObject::callStaticObjectMethod(
      "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
      QJniObject::fromString(url.toString(QUrl::FullyEncoded))
          .object<jstring>());
  const jobjectArray columns = env->NewObjectArray(
      1, env.findClass("java/lang/String"),
      QJniObject::fromString(QStringLiteral("_data")).object<jstring>());
  const QJniObject cursor =
      context()
          .callObjectMethod("getContentResolver",
                            "()Landroid/content/ContentResolver;")
          .callObjectMethod(
              "query",
              "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;"
              "[Ljava/lang/String;Ljava/lang/String;)"
              "Landroid/database/Cursor;",
              uri.object(), columns, jstring(nullptr), jobjectArray(nullptr),
              jstring(nullptr));
  env->DeleteLocalRef(columns);
  if (env.checkAndClearExceptions() || !cursor.isValid()) return QString();
  QString path;
  if (cursor.callMethod<jboolean>("moveToFirst")) {
    path = cursor
               .callObjectMethod("getString", "(I)Ljava/lang/String;",
                                 static_cast<jint>(0))
               .toString();
  }
  cursor.callMethod<void>("close");
  env.checkAndClearExceptions();
  return path;
}

// Java's PlayerActivity.opened(String): a new intent's URI, on Android's
// main thread.
void onOpened(JNIEnv* env, jclass, jstring uri) {
  const char* chars = env->GetStringUTFChars(uri, nullptr);
  const QUrl url(QString::fromUtf8(chars), QUrl::StrictMode);
  env->ReleaseStringUTFChars(uri, chars);
  QMetaObject::invokeMethod(
      qApp,
      [url] {
        if (instance) emit instance->opened(OpenWith::resolve(url));
      },
      Qt::QueuedConnection);
}

// Java's PlayerActivity.shared(String, boolean): a link shared from another
// app, on Android's main thread.
void onShared(JNIEnv* env, jclass, jstring text, jboolean download) {
  QString shared;
  if (text) {
    const char* chars = env->GetStringUTFChars(text, nullptr);
    shared = QString::fromUtf8(chars);
    env->ReleaseStringUTFChars(text, chars);
  }
  const QString link = OpenWith::linkIn(shared);
  QMetaObject::invokeMethod(
      qApp,
      [link, download] {
        if (!instance) return;
        if (download) {
          emit instance->downloadRequested(link);
        } else if (!link.isEmpty()) {
          emit instance->opened(QUrl(link));
        }
      },
      Qt::QueuedConnection);
}

// The intent the app was started with, if it is a share (ACTION_SEND).
QJniObject startShare() {
  QJniObject intent =
      context().callObjectMethod("getIntent", "()Landroid/content/Intent;");
  if (!intent.isValid() ||
      intent.callObjectMethod("getAction", "()Ljava/lang/String;").toString() !=
          QLatin1String("android.intent.action.SEND")) {
    return QJniObject();
  }
  return intent;
}

bool isShareDownload(const QJniObject& intent) {
  return QJniObject::callStaticMethod<jboolean>(kActivity, "isShareDownload",
                                                "(Landroid/content/Intent;)Z",
                                                intent.object());
}

QString sharedText(const QJniObject& intent) {
  return QJniObject::callStaticObjectMethod(
             kActivity, "sharedText",
             "(Landroid/content/Intent;)Ljava/lang/String;", intent.object())
      .toString();
}

#endif

}  // namespace

OpenWith::OpenWith(QObject* parent) : QObject(parent) {
  instance = this;
#ifdef Q_OS_ANDROID
  static const bool registered = [] {
    QJniEnvironment env;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): JNI's void*
    auto* const opened = reinterpret_cast<void*>(onOpened);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): JNI's void*
    auto* const shared = reinterpret_cast<void*>(onShared);
    return env.registerNativeMethods(
        kActivity, {{"opened", "(Ljava/lang/String;)V", opened},
                    {"shared", "(Ljava/lang/String;Z)V", shared}});
  }();
  Q_UNUSED(registered)
#endif
}

OpenWith::~OpenWith() = default;

QUrl OpenWith::startUrl() {
#ifdef Q_OS_ANDROID
  if (const QJniObject share = startShare(); share.isValid()) {
    const QString link =
        isShareDownload(share) ? QString() : linkIn(sharedText(share));
    return link.isEmpty() ? QUrl() : QUrl(link);
  }
  const QJniObject intent =
      context().callObjectMethod("getIntent", "()Landroid/content/Intent;");
  if (!intent.isValid() ||
      intent.callObjectMethod("getAction", "()Ljava/lang/String;").toString() !=
          QLatin1String("android.intent.action.VIEW")) {
    return QUrl();
  }
  const QJniObject data =
      intent.callObjectMethod("getData", "()Landroid/net/Uri;");
  if (!data.isValid()) return QUrl();
  return resolve(QUrl(data.toString(), QUrl::StrictMode));
#else
  return QUrl();
#endif
}

QUrl OpenWith::resolve(const QUrl& url) {
  if (url.scheme() != QLatin1String("content")) return url;
  QString path;
  if (url.host() == QLatin1String("com.android.externalstorage.documents")) {
    // The Files app: .../document/primary%3AMovies%2Fclip.mp4.
    const QString id = QUrl::fromPercentEncoding(
        url.path(QUrl::FullyEncoded).section(u'/', -1).toUtf8());
    if (id.startsWith(QLatin1String("primary:"))) {
      path = FileBrowser::storagePath() + QLatin1Char('/') + id.mid(8);
    }
  }
#ifdef Q_OS_ANDROID
  if (url.host() == QLatin1String("media")) path = mediaStorePath(url);
#endif
  const QFileInfo file(path);
  return !path.isEmpty() && file.isFile() && file.isReadable()
             ? QUrl::fromLocalFile(file.absoluteFilePath())
             : url;
}

QString OpenWith::startDownload() {
#ifdef Q_OS_ANDROID
  const QJniObject share = startShare();
  if (!share.isValid() || !isShareDownload(share)) return QString();
  return linkIn(sharedText(share));
#else
  return QString();
#endif
}

QString OpenWith::linkIn(const QString& text) {
  static const QRegularExpression link(
      QStringLiteral(R"(https?://\S+)"),
      QRegularExpression::CaseInsensitiveOption);
  return link.match(text).captured();
}

void OpenWith::returnToSender(const QString& message) {
#ifdef Q_OS_ANDROID
  QJniObject::callStaticMethod<void>(
      kActivity, "returnToSender",
      "(Landroid/app/Activity;Ljava/lang/String;)V", context().object(),
      QJniObject::fromString(message).object<jstring>());
#else
  Q_UNUSED(message)
#endif
}
