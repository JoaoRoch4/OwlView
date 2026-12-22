// SPDX-License-Identifier: BSD-3-Clause

#include "openwith.h"

#include <QFileInfo>
#include <QPointer>
#include <QRegularExpression>
#include <QString>
#include <bit>

#include "addresses.h"
#include "filebrowser.h"
#include "linkprompt.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QMetaObject>
#endif

namespace owl::android::app {

namespace {

/**
 * The one instance (QML's singleton), for the intents Java passes on. Only
 * read and written on the main thread.
 */
QPointer<OpenWith> instance;

#ifdef Q_OS_ANDROID

/** android/src/com/rocha/owlview/PlayerActivity.kt. */
constexpr char kActivity[] = OWL_JNI_CLASS("PlayerActivity");

QJniObject context() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object());
}

/**
 * The file a MediaStore URI stands for: its _data column, the path, which
 * Android still fills for an app with "All files access".
 */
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
              uri.object(), columns, static_cast<jstring>(nullptr),
              static_cast<jobjectArray>(nullptr),
              static_cast<jstring>(nullptr));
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

/** A Java string's UTF-8 as a QString; empty for null. */
QString fromJava(JNIEnv* env, jstring text) {
  if (!text) return QString();
  const char* chars = env->GetStringUTFChars(text, nullptr);
  QString string = QString::fromUtf8(chars);
  env->ReleaseStringUTFChars(text, chars);
  return string;
}

/**
 * Java's PlayerActivity.opened(String, String, boolean): a new intent's URI
 * and title, and whether the Image Board Helper sent it (EXTRA_MODE), on
 * Android's main thread.
 */
void onOpened(JNIEnv* env, jclass, jstring uri, jstring title,
              jboolean from_script) {
  const QUrl url(fromJava(env, uri), QUrl::StrictMode);
  const QString name = fromJava(env, title);
  const bool ask =
      owl::connection::link::linkprompt::asks(url, from_script != JNI_FALSE);
  QMetaObject::invokeMethod(
      qApp,
      [url, name, ask] {
        if (instance) emit instance->opened(OpenWith::resolve(url), name, ask);
      },
      Qt::QueuedConnection);
}

/**
 * Java's PlayerActivity.shared(String, boolean): a link shared from another
 * app, on Android's main thread.
 */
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
          emit instance->downloadRequested(link, false, QString(), QString(),
                                           QString());
        } else if (!link.isEmpty()) {
          // "Play video": the share sheet already said which.
          emit instance->opened(QUrl(link), QString(), false);
        }
      },
      Qt::QueuedConnection);
}

/** A Java string as text; empty for null. */
QString textOf(JNIEnv* env, jstring string) {
  if (!string) return QString();
  const char* chars = env->GetStringUTFChars(string, nullptr);
  const QString text = QString::fromUtf8(chars);
  env->ReleaseStringUTFChars(string, chars);
  return text;
}

/**
 * Java's PlayerActivity.fetch(String, boolean, String, String, String): a
 * link opened with EXTRA_MODE, to download, with its post's extras (empty
 * without), on Android's main thread.
 */
void onFetch(JNIEnv* env, jclass, jstring link, jboolean reduce,
             jstring postUrl, jstring postSite, jstring postId) {
  const QString text = textOf(env, link);
  const QString url = textOf(env, postUrl);
  const QString site = textOf(env, postSite);
  const QString id = textOf(env, postId);
  QMetaObject::invokeMethod(
      qApp,
      [text, reduce, url, site, id] {
        if (instance) {
          emit instance->downloadRequested(text, reduce, url, site, id);
        }
      },
      Qt::QueuedConnection);
}

/**
 * The intent the app was started with, if it is an ACTION_VIEW whose
 * EXTRA_MODE asks for a download: that mode ("download" or "reduce").
 */
QString startViewMode(const QJniObject& intent) {
  if (!intent.isValid() ||
      intent.callObjectMethod("getAction", "()Ljava/lang/String;").toString() !=
          QLatin1String("android.intent.action.VIEW")) {
    return QString();
  }
  return QJniObject::callStaticObjectMethod(
             kActivity, "viewMode",
             "(Landroid/content/Intent;)Ljava/lang/String;", intent.object())
      .toString();
}

QJniObject startIntent() {
  return context().callObjectMethod("getIntent", "()Landroid/content/Intent;");
}

/** The intent the app was started with, if it is a share (ACTION_SEND). */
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

/**
 * Java's PlayerActivity.settingsAsked(): APPLICATION_PREFERENCES while the
 * app runs, on Android's main thread.
 */
void onSettingsAsked(JNIEnv* /*env*/, jclass) {
  QMetaObject::invokeMethod(
      qApp,
      [] {
        if (instance) emit instance->settingsAsked();
      },
      Qt::QueuedConnection);
}

/**
 * Java's PlayerActivity.placeAsked(String): the gallery's, the music's or the
 * files' entry opened while the app runs, on Android's main thread.
 */
void onPlaceAsked(JNIEnv* env, jclass, jstring place) {
  const QString name = textOf(env, place);
  QMetaObject::invokeMethod(
      qApp,
      [name] {
        if (instance) emit instance->placeAsked(name);
      },
      Qt::QueuedConnection);
}

#endif

}  // namespace

OpenWith::OpenWith(QObject* parent) : QObject(parent) {
  instance = this;
#ifdef Q_OS_ANDROID
  static const bool registered = [] {
    QJniEnvironment env;
    // JNI's void*.
    auto* const opened = std::bit_cast<void*>(&onOpened);
    // JNI's void*.
    auto* const shared = std::bit_cast<void*>(&onShared);
    // JNI's void*.
    auto* const fetch = std::bit_cast<void*>(&onFetch);
    // JNI's void*.
    auto* const settings = std::bit_cast<void*>(&onSettingsAsked);
    // JNI's void*.
    auto* const place = std::bit_cast<void*>(&onPlaceAsked);
    return env.registerNativeMethods(
        kActivity,
        {{"opened", "(Ljava/lang/String;Ljava/lang/String;Z)V", opened},
         {"shared", "(Ljava/lang/String;Z)V", shared},
         {"fetch",
          "(Ljava/lang/String;ZLjava/lang/String;Ljava/lang/String;Ljava/"
          "lang/String;)V",
          fetch},
         {"settingsAsked", "()V", settings},
         {"placeAsked", "(Ljava/lang/String;)V", place}});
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
  const QJniObject intent = startIntent();
  if (!intent.isValid() ||
      intent.callObjectMethod("getAction", "()Ljava/lang/String;").toString() !=
          QLatin1String("android.intent.action.VIEW") ||
      !startViewMode(intent).isEmpty()) {  // A download (startDownload).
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
  if (url.host() == QLatin1String(OWL_STORAGE_AUTHORITY)) {
    // The Files app: .../document/primary%3AMovies%2Fclip.mp4.
    const QString id = QUrl::fromPercentEncoding(
        url.path(QUrl::FullyEncoded).section(u'/', -1).toUtf8());
    static const QLatin1String kPrimary(OWL_STORAGE_PRIMARY);
    if (id.startsWith(kPrimary)) {
      path = owl::storage::FileBrowser::storagePath() + QLatin1Char('/') +
             id.mid(kPrimary.size());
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
  if (const QJniObject intent = startIntent();
      !startViewMode(intent).isEmpty()) {
    const QJniObject data =
        intent.callObjectMethod("getData", "()Landroid/net/Uri;");
    return data.isValid() ? data.toString() : QString();
  }
  const QJniObject share = startShare();
  if (!share.isValid() || !isShareDownload(share)) return QString();
  return linkIn(sharedText(share));
#else
  return QString();
#endif
}

QString OpenWith::startTitle() {
#ifdef Q_OS_ANDROID
  // The same intent startUrl() plays: an ACTION_VIEW not asking for a
  // download.
  const QJniObject intent = startIntent();
  if (!intent.isValid() ||
      intent.callObjectMethod("getAction", "()Ljava/lang/String;").toString() !=
          QLatin1String("android.intent.action.VIEW") ||
      !startViewMode(intent).isEmpty()) {
    return QString();
  }
  return QJniObject::callStaticObjectMethod(
             kActivity, "titleOf",
             "(Landroid/content/Intent;)Ljava/lang/String;", intent.object())
      .toString();
#else
  return QString();
#endif
}

bool OpenWith::startAsks() {
#ifdef Q_OS_ANDROID
  // A share is never asked ("Play video" and "Download video" say which).
  if (startShare().isValid()) return false;
  const QUrl url = startUrl();
  if (url.isEmpty()) return false;
  const QJniObject intent = startIntent();
  const bool from_script = intent.callMethod<jboolean>(
      "hasExtra", "(Ljava/lang/String;)Z",
      QJniObject::fromString(QStringLiteral(OWL_EXTRA_MODE)).object<jstring>());
  return owl::connection::link::linkprompt::asks(url, from_script);
#else
  return false;
#endif
}

#ifdef Q_OS_ANDROID
namespace {

/** The start intent's extra name, if it asks for a download; else empty. */
QString startExtra(const char* name) {
  const QJniObject intent = startIntent();
  if (startViewMode(intent).isEmpty()) return QString();
  return intent
      .callObjectMethod(
          "getStringExtra", "(Ljava/lang/String;)Ljava/lang/String;",
          QJniObject::fromString(QString::fromLatin1(name)).object<jstring>())
      .toString();
}

}  // namespace
#endif

QString OpenWith::startPostUrl() {
#ifdef Q_OS_ANDROID
  return startExtra(OWL_EXTRA_POST_URL);
#else
  return QString();
#endif
}

QString OpenWith::startPostSite() {
#ifdef Q_OS_ANDROID
  return startExtra(OWL_EXTRA_POST_SITE);
#else
  return QString();
#endif
}

QString OpenWith::startPostId() {
#ifdef Q_OS_ANDROID
  return startExtra(OWL_EXTRA_POST_ID);
#else
  return QString();
#endif
}

bool OpenWith::startReduce() {
#ifdef Q_OS_ANDROID
  return startViewMode(startIntent()) == QLatin1String("reduce");
#else
  return false;
#endif
}

bool OpenWith::startSettings() {
#ifdef Q_OS_ANDROID
  const QJniObject intent = startIntent();
  return intent.isValid() &&
         intent.callObjectMethod("getAction", "()Ljava/lang/String;")
                 .toString() ==
             QLatin1String("android.intent.action.APPLICATION_PREFERENCES");
#else
  return false;
#endif
}

QString OpenWith::startPlace() {
#ifdef Q_OS_ANDROID
  const QJniObject intent = startIntent();
  if (!intent.isValid()) return QString();
  return QJniObject::callStaticObjectMethod(
             kActivity, "placeOf",
             "(Landroid/content/Intent;)Ljava/lang/String;", intent.object())
      .toString();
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

}  // namespace owl::android::app

#include "moc_openwith.cpp"  // IWYU pragma: keep
