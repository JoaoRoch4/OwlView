// SPDX-License-Identifier: BSD-3-Clause

#include "ytdlp.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QSettings>
#include <ranges>
#include <string>
#include <string_view>

#include "applogcalls.h"
#include "pythonlaunch.h"

#ifdef Q_OS_ANDROID
#include <QDir>
#include <QFileInfo>
#include <QJniObject>

#include "jnicall.h"
#include "pathaddresses.h"
#else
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

/** A run's end, as run() tells it. */
Run runOf(const owl::async::process_result& process) {
  Run result;
  if (!process.spawn_error.empty()) {
    result.error = translate("yt-dlp failed.") + u' ' +
                   QString::fromStdString(process.spawn_error);
    return result;
  }
  if (process.cancelled) {
    result.error = translate("Cancelled.");
    return result;
  }
  result.out = QString::fromStdString(process.out);
  // Its stderr, as youtubedl-android's YoutubeDLException(err) had it.
  if (process.signal != 0 || process.exit_code != 0) {
    result.error = errorIn(QString::fromStdString(process.err));
  }
  return result;
}

/** yt-dlp's stdout, line by line, to lines (its progress). */
owl::async::line_handler outLines(const LineHandler& lines) {
  if (!lines) return {};
  return [&lines](owl::async::stream from, std::string_view line) {
    if (from == owl::async::stream::out) {
      lines(
          QString::fromUtf8(line.data(), static_cast<qsizetype>(line.size())));
    }
  };
}

#ifdef Q_OS_ANDROID

constexpr char kYoutubeDL[] = "com/yausername/youtubedl_android/YoutubeDL";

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

/** Extracts Python and yt-dlp the first time (seconds); the error, if any. */
QString init() {
  QString error;
  callThrowing(youtubeDL(), "init", "(Landroid/content/Context;)V", error,
               context().object());
  return error;
}

/**
 * What youtubedl-android extracted at path (OWL_YTDLP_UNPACKED), in the app's
 * no-backup folder; empty without one.
 */
QString unpacked(QLatin1StringView path) {
  const QJniObject dir =
      context().callObjectMethod("getNoBackupFilesDir", "()Ljava/io/File;");
  if (!dir.isValid()) return {};
  return dir.callObjectMethod("getAbsolutePath", "()Ljava/lang/String;")
             .toString() +
         u'/' + path;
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
  // The APK's yt-dlp in place of the one extracted for an older build (the
  // library only extracts a missing one). Its own settings object: this runs
  // on a worker thread. No update from GitHub any more (the user,
  // 2026-12-12: "desliga essa função"): the yt-dlp is the APK's.
  QSettings settings;
  if (dropStaleBundle(unpacked(QLatin1StringView(OWL_YTDLP_UNPACKED)),
                      QCoreApplication::applicationVersion(), settings)) {
    owl::core::applog::info(
        owl::core::applog::kWeb,
        "yt-dlp: the APK's replaces the one extracted for an older build");
  }
  // Its libraries have the player's names, too.
  if (const QString old = unpacked(QLatin1StringView(OWL_OLD_FFMPEG_UNPACKED));
      !old.isEmpty() && QFileInfo::exists(old)) {
    const bool dropped = QDir(old).removeRecursively();
    owl::core::applog::info(owl::core::applog::kWeb,
                            "yt-dlp: the FFmpeg of its own dropped: {}",
                            dropped);
  }
  QString error = init();
  if (!error.isEmpty()) return error;
  owl::core::applog::info(owl::core::applog::kWeb, "yt-dlp: prepared in {} ms",
                          clock.restart());
#else
  Q_UNUSED(status)  // Updating is its package manager's job.
#endif
  prepared = true;
  return QString();
}

bool dropStaleBundle(const QString& unpacked, const QString& build,
                     QSettings& settings) {
  static const QString key = QStringLiteral("ytdlp/extractedFor");
  if (settings.value(key).toString() == build) return false;
  const bool dropped = !unpacked.isEmpty() && QFile::remove(unpacked);
  settings.setValue(key, build);
  settings.sync();
  return dropped;
}

#ifdef Q_OS_ANDROID

Run run(const QUrl& url, const QStringList& options, const QString& process_id,
        const LineHandler& lines) {
  // The C++ opens it (the user, 2026-12-27: "a e b em
  // owl::async::process"), as youtubedl-android 0.18.1 did.
  return runOf(owl::async::run_process(
      owl::connection::python::ytDlpSpec(owl::connection::python::pythonPaths(),
                                         options, url, process_id),
      outLines(lines)));
}

#else

/** A yt-dlp on PATH (Termux: pkg install yt-dlp). */
Run run(const QUrl& url, const QStringList& options, const QString& process_id,
        const LineHandler& lines) {
  const QString program =
      QStandardPaths::findExecutable(QStringLiteral("yt-dlp"));
  if (program.isEmpty()) {
    Run result;
    result.error = translate("yt-dlp isn't installed (pkg install yt-dlp).");
    return result;
  }
  owl::async::process_spec spec;
  spec.id = process_id.toStdString();
  spec.name = owl::connection::python::kYtDlpName;
  spec.program = QFile::encodeName(program).toStdString();
  for (const QString& option : options)
    spec.args.push_back(option.toStdString());
  spec.args.push_back(url.toString(QUrl::FullyEncoded).toStdString());
  return runOf(owl::async::run_process(spec, outLines(lines)));
}

#endif

void cancel(const QString& process_id) {
  owl::async::cancel_process(process_id.toStdString());
}

}  // namespace owl::connection::web::ytdlp
