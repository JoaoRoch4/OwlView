// SPDX-License-Identifier: BSD-3-Clause

#include "ytdlp.h"

#include <QCoreApplication>
#include <QDate>
#include <QElapsedTimer>
#include <QMutex>
#include <QMutexLocker>
#include <QSettings>
#include <bit>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <ranges>

#include "addresses.h"
#include "jnicall.h"
#else
#include <QProcess>
#include <QSet>
#include <QStandardPaths>
#endif

namespace owl::connection::web::ytdlp {
namespace {

QString translate(const char* text) {
  return QCoreApplication::translate("ytdlp", text);
}

/**
 * yt-dlp's own words for what went wrong: its last "ERROR:" line, else the
 * last line it wrote.
 */
QString errorIn(const QString& output) {
  const QStringList lines = output.split(u'\n', Qt::SkipEmptyParts);
  for (const auto& line : std::ranges::reverse_view(lines)) {
    if (line.startsWith(QLatin1String("ERROR:"))) return line.mid(6).trimmed();
  }
  return lines.isEmpty() ? translate("yt-dlp failed.") : lines.last().trimmed();
}

#ifdef Q_OS_ANDROID

constexpr char kYoutubeDL[] = "com/yausername/youtubedl_android/YoutubeDL";
constexpr char kRequest[] = "com/yausername/youtubedl_android/YoutubeDLRequest";
/** android/src/com/rocha/owlview/YtDlpLines.kt. */
constexpr char kLines[] = OWL_JNI_CLASS("YtDlpLines");

QJniObject youtubeDL() {
  return QJniObject::callStaticObjectMethod(
      kYoutubeDL, "getInstance",
      "()Lcom/yausername/youtubedl_android/YoutubeDL;");
}

QJniObject context() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object());
}

/**
 * Calls a method of object that may throw (jnicall.h): yt-dlp's errors come
 * as Java exceptions. The result, or yt-dlp's words for the error in error.
 */
template <typename... Args>
QJniObject callThrowing(const QJniObject& object, const char* name,
                        const char* signature, QString& error, Args... args) {
  const QJniObject result =
      owl::android::jni::call(object, name, signature, error, args...);
  if (!error.isEmpty()) error = errorIn(error);
  return result;
}

/**
 * The calling thread's context class loader set to the app's. A thread Qt
 * attached to the JVM from C++ has none (null), and the library's updater
 * loads classes through it: commons-io's Java7Support failed in its static
 * initializer (NullPointerException in ClassLoader.loadClass, an
 * ExceptionInInitializerError), so yt-dlp never updated past the 2025.11.12
 * it ships, and YouTube refused that one (403; found 2026-11-16 by
 * jni::takeException's causes). Called before anything touches commons-io:
 * a class whose initializer failed stays broken for the whole run.
 */
void useAppClassLoader() {
  const QJniObject loader =
      context().callObjectMethod("getClassLoader", "()Ljava/lang/ClassLoader;");
  QJniObject::callStaticObjectMethod("java/lang/Thread", "currentThread",
                                     "()Ljava/lang/Thread;")
      .callMethod<void>("setContextClassLoader", "(Ljava/lang/ClassLoader;)V",
                        loader.object());
}

/**
 * Extracts Python, yt-dlp and FFmpeg the first time (seconds); the error, if
 * any.
 */
QString init() {
  QString error;
  callThrowing(youtubeDL(), "init", "(Landroid/content/Context;)V", error,
               context().object());
  if (!error.isEmpty()) return error;
  // The FFmpeg yt-dlp joins HD video and audio with (the downloads).
  const QJniObject ffmpeg = QJniObject::callStaticObjectMethod(
      "com/yausername/ffmpeg/FFmpeg", "getInstance",
      "()Lcom/yausername/ffmpeg/FFmpeg;");
  callThrowing(ffmpeg, "init", "(Landroid/content/Context;)V", error,
               context().object());
  return error;
}

/** yt-dlp's latest stable release, from GitHub; the error, if any. */
QString update() {
  const QJniObject channel = QJniObject::getStaticObjectField(
      "com/yausername/youtubedl_android/YoutubeDL$UpdateChannel", "_STABLE",
      "Lcom/yausername/youtubedl_android/YoutubeDL$UpdateChannel$STABLE;");
  QString error;
  callThrowing(youtubeDL(), "updateYoutubeDL",
               "(Landroid/content/Context;Lcom/yausername/youtubedl_android/"
               "YoutubeDL$UpdateChannel;)Lcom/yausername/youtubedl_android/"
               "YoutubeDL$UpdateStatus;",
               error, context().object(), channel.object());
  return error;
}

QString version() {
  return youtubeDL()
      .callObjectMethod("version",
                        "(Landroid/content/Context;)Ljava/lang/String;",
                        context().object())
      .toString();
}

/**
 * YtDlpLines.onLine, on the library's thread that reads yt-dlp's output:
 * handle is the LineHandler of the run in progress, which outlives it (the
 * library joins that thread before execute returns).
 */
void JNICALL onLine(JNIEnv* /*env*/, jclass /*clazz*/, jlong handle,
                    jstring line) {
  // A pointer the Java side keeps as a long (run() below).
  const auto* lines = std::bit_cast<const LineHandler*>(handle);
  (*lines)(QJniObject(line).toString());
}

bool registerLines() {
  static const bool registered = [] {
    QJniEnvironment env;
    // JNI's void*.
    auto* const on_line = std::bit_cast<void*>(&onLine);
    return env.registerNativeMethods(
        kLines, {{"onLine", "(JLjava/lang/String;)V", on_line}});
  }();
  return registered;
}

#else

QMutex cancel_mutex;
/**
 * The runs to stop, by process id. Ids are never reused, so one cancelled
 * after its run ended stays here harmlessly.
 */
QSet<QString> cancelled;

bool takeCancelled(const QString& process_id) {
  const QMutexLocker lock(&cancel_mutex);
  return cancelled.remove(process_id);
}

#endif

}  // namespace

QString prepare(const StatusHandler& status) {
  static QMutex mutex;
  static bool prepared = false;
  const QMutexLocker lock(&mutex);
  if (prepared) return QString();
#ifdef Q_OS_ANDROID
  QElapsedTimer clock;
  clock.start();
  // status may be empty (gallery-dl's prepare({})): calling an empty
  // std::function throws std::bad_function_call, which ended the app.
  if (status) {
    status(translate("Preparing yt-dlp (the first time takes a while)…"));
  }
  useAppClassLoader();
  QString error = init();
  if (!error.isEmpty()) return error;
  qInfo("yt-dlp: prepared in %lld ms", clock.restart());
  // Its own settings object: this runs on a worker thread. At most one try
  // a day, whatever its result: the date used to be kept only when the
  // update worked, so one that failed (no network, GitHub's rate limit) was
  // tried again before every link and download of each new run.
  // The key's "2": every try before useAppClassLoader() failed, so a run
  // with it tries again at once instead of the day after.
  QSettings settings;
  if (settings.value("linkresolver/updateTried2").toDate() !=
      QDate::currentDate()) {
    settings.setValue("linkresolver/updateTried2", QDate::currentDate());
    settings.sync();
    if (status) status(translate("Updating yt-dlp…"));
    const QString update_error = update();
    qInfo("yt-dlp: update %s in %lld ms, version %s",
          update_error.isEmpty() ? "done" : qPrintable(update_error),
          clock.restart(), qPrintable(version()));
    // A failed update leaves the old yt-dlp, still worth a try.
    if (update_error.isEmpty()) {
      settings.setValue("linkresolver/updated", QDate::currentDate());
    }
  }
#else
  Q_UNUSED(status)  // Updating is its package manager's job.
#endif
  prepared = true;
  return QString();
}

#ifdef Q_OS_ANDROID

Run run(const QUrl& url, const QStringList& options, const QString& process_id,
        const LineHandler& lines) {
  QJniObject list("java/util/ArrayList");
  for (const QString& option : options) {
    list.callMethod<jboolean>("add", "(Ljava/lang/Object;)Z",
                              QJniObject::fromString(option).object());
  }
  const QJniObject request(
      kRequest, "(Ljava/lang/String;)V",
      QJniObject::fromString(url.toString(QUrl::FullyEncoded))
          .object<jstring>());
  request.callObjectMethod(
      "addCommands",
      "(Ljava/util/List;)Lcom/yausername/youtubedl_android/YoutubeDLRequest;",
      list.object());
  QJniObject callback;
  if (lines) {
    if (registerLines()) {
      // The handler's address goes to Java as a jlong.
      callback = QJniObject(kLines, "(J)V", std::bit_cast<jlong>(&lines));
    } else {
      qWarning("yt-dlp: no progress, YtDlpLines' native method not registered");
    }
  }
  Run result;
  const QJniObject response = callThrowing(
      youtubeDL(), "execute",
      "(Lcom/yausername/youtubedl_android/YoutubeDLRequest;Ljava/lang/"
      "String;Lkotlin/jvm/functions/Function3;)Lcom/yausername/"
      "youtubedl_android/YoutubeDLResponse;",
      result.error, request.object(),
      QJniObject::fromString(process_id).object(), callback.object());
  if (result.error.isEmpty() && response.isValid()) {
    result.out =
        response.callObjectMethod("getOut", "()Ljava/lang/String;").toString();
  }
  return result;
}

void cancel(const QString& process_id) {
  QJniEnvironment env;
  youtubeDL().callMethod<jboolean>(
      "destroyProcessById", "(Ljava/lang/String;)Z",
      QJniObject::fromString(process_id).object<jstring>());
  env.checkAndClearExceptions();
}

#else

/** A yt-dlp on PATH (Termux: pkg install yt-dlp). */
Run run(const QUrl& url, const QStringList& options, const QString& process_id,
        const LineHandler& lines) {
  Run result;
  const QString program = QStandardPaths::findExecutable("yt-dlp");
  if (program.isEmpty()) {
    result.error = translate("yt-dlp isn't installed (pkg install yt-dlp).");
    return result;
  }
  QProcess process;
  process.start(program, QStringList(options)
                             << url.toString(QUrl::FullyEncoded));
  QByteArray out;
  const auto readLines = [&] {
    out += process.readAllStandardOutput();
    qsizetype end;
    while ((end = out.indexOf('\n')) >= 0) {
      const QString line = QString::fromUtf8(out.left(end)).trimmed();
      out.remove(0, end + 1);
      result.out += line + u'\n';
      if (lines) lines(line);
    }
  };
  while (!process.waitForFinished(200)) {
    if (process.state() == QProcess::NotRunning) break;
    readLines();
    if (takeCancelled(process_id)) {
      process.kill();
      process.waitForFinished();
      result.error = translate("Cancelled.");
      return result;
    }
  }
  readLines();
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    result.error = errorIn(QString::fromUtf8(process.readAllStandardError()));
  }
  return result;
}

void cancel(const QString& process_id) {
  const QMutexLocker lock(&cancel_mutex);
  cancelled.insert(process_id);
}

#endif

}  // namespace owl::connection::web::ytdlp
