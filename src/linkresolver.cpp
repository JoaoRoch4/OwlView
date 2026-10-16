// SPDX-License-Identifier: BSD-3-Clause

#include "linkresolver.h"

#include <QCoreApplication>
#include <QDate>
#include <QElapsedTimer>
#include <QMetaObject>
#include <QStringList>
#include <optional>
#include <rfl/json.hpp>
#include <string>

#include "mediakind.h"
#include "playlistmodel.h"

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#else
#include <QProcess>
#include <QStandardPaths>
#endif

namespace {

// yt-dlp's --print below, as JSON: any field may be missing or null (a live
// stream has no duration).
struct Info {
  std::optional<std::string> title;
  std::optional<double> duration;
  std::optional<std::string> url;
  std::optional<std::string> thumbnail;
  std::optional<std::string> format_id;
  std::optional<std::string> protocol;
};

// The best single file with video and audio, else the best audio: never a
// merged format, which has two URLs where the player opens one.
constexpr char kFormat[] = "b/ba";
constexpr char kPrint[] =
    "%(.{title,duration,url,thumbnail,format_id,protocol})j";

QString translate(const char* text) {
  return QCoreApplication::translate("LinkResolver", text);
}

// yt-dlp's own words for what went wrong: its last "ERROR:" line, else the
// last line it wrote.
QString errorIn(const QString& output) {
  const QStringList lines = output.split(u'\n', Qt::SkipEmptyParts);
  for (auto it = lines.crbegin(); it != lines.crend(); ++it) {
    if (it->startsWith(QLatin1String("ERROR:"))) return it->mid(6).trimmed();
  }
  return lines.isEmpty() ? translate("yt-dlp failed.") : lines.last().trimmed();
}

struct Run {
  QString out;
  QString error;  // Empty when it worked.
};

#ifdef Q_OS_ANDROID

constexpr char kYoutubeDL[] = "com/yausername/youtubedl_android/YoutubeDL";
constexpr char kRequest[] = "com/yausername/youtubedl_android/YoutubeDLRequest";

QJniObject youtubeDL() {
  return QJniObject::callStaticObjectMethod(
      kYoutubeDL, "getInstance",
      "()Lcom/yausername/youtubedl_android/YoutubeDL;");
}

QJniObject context() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object());
}

// The pending Java exception's message (yt-dlp's output is in it), cleared;
// empty when there is none.
QString takeException(QJniEnvironment& env) {
  if (!env->ExceptionCheck()) return QString();
  const jthrowable thrown = env->ExceptionOccurred();
  env->ExceptionClear();
  const QString message =
      QJniObject(thrown)
          .callObjectMethod("getMessage", "()Ljava/lang/String;")
          .toString();
  env->ExceptionClear();
  env->DeleteLocalRef(thrown);
  return message.isEmpty() ? translate("yt-dlp failed.") : errorIn(message);
}

// Extracts Python and yt-dlp the first time (seconds); the error, if any.
QString prepare() {
  QJniEnvironment env;
  youtubeDL().callMethod<void>("init", "(Landroid/content/Context;)V",
                               context().object());
  return takeException(env);
}

// yt-dlp's latest stable release, from GitHub; the error, if any.
QString update() {
  QJniEnvironment env;
  const QJniObject channel = QJniObject::getStaticObjectField(
      "com/yausername/youtubedl_android/YoutubeDL$UpdateChannel", "_STABLE",
      "Lcom/yausername/youtubedl_android/YoutubeDL$UpdateChannel$STABLE;");
  youtubeDL().callObjectMethod(
      "updateYoutubeDL",
      "(Landroid/content/Context;Lcom/yausername/youtubedl_android/"
      "YoutubeDL$UpdateChannel;)Lcom/yausername/youtubedl_android/"
      "YoutubeDL$UpdateStatus;",
      context().object(), channel.object());
  return takeException(env);
}

QString version() {
  QJniEnvironment env;
  const QString name =
      youtubeDL()
          .callObjectMethod("version",
                            "(Landroid/content/Context;)Ljava/lang/String;",
                            context().object())
          .toString();
  env.checkAndClearExceptions();
  return name;
}

Run execute(const QUrl& page, const QString& process_id) {
  QJniEnvironment env;
  QJniObject request(kRequest, "(Ljava/lang/String;)V",
                     QJniObject::fromString(page.toString(QUrl::FullyEncoded))
                         .object<jstring>());
  const char* const kAdd1 =
      "(Ljava/lang/String;)Lcom/yausername/youtubedl_android/"
      "YoutubeDLRequest;";
  const char* const kAdd2 =
      "(Ljava/lang/String;Ljava/lang/String;)Lcom/yausername/"
      "youtubedl_android/YoutubeDLRequest;";
  const auto string = [](const char* text) {
    return QJniObject::fromString(QString::fromUtf8(text));
  };
  request.callObjectMethod("addOption", kAdd1,
                           string("--no-playlist").object<jstring>());
  request.callObjectMethod("addOption", kAdd2, string("-f").object<jstring>(),
                           string(kFormat).object<jstring>());
  request.callObjectMethod("addOption", kAdd2,
                           string("--print").object<jstring>(),
                           string(kPrint).object<jstring>());
  Run run;
  run.error = takeException(env);
  if (!run.error.isEmpty()) return run;
  const QJniObject response = youtubeDL().callObjectMethod(
      "execute",
      "(Lcom/yausername/youtubedl_android/YoutubeDLRequest;Ljava/lang/"
      "String;)Lcom/yausername/youtubedl_android/YoutubeDLResponse;",
      request.object(), QJniObject::fromString(process_id).object<jstring>());
  run.error = takeException(env);
  if (run.error.isEmpty() && response.isValid()) {
    run.out =
        response.callObjectMethod("getOut", "()Ljava/lang/String;").toString();
  }
  return run;
}

void destroy(const QString& process_id) {
  QJniEnvironment env;
  youtubeDL().callMethod<jboolean>(
      "destroyProcessById", "(Ljava/lang/String;)Z",
      QJniObject::fromString(process_id).object<jstring>());
  env.checkAndClearExceptions();
}

#else

QString prepare() { return QString(); }
QString update() { return QString(); }  // Its package manager's job.
QString version() { return QString(); }

// A yt-dlp on PATH (Termux: pkg install yt-dlp), stopped when generation
// moves on.
Run execute(const QUrl& page, const std::atomic<int>& generation, int wanted) {
  Run run;
  const QString program = QStandardPaths::findExecutable("yt-dlp");
  if (program.isEmpty()) {
    run.error = translate("yt-dlp isn't installed (pkg install yt-dlp).");
    return run;
  }
  QProcess process;
  process.start(program,
                {QStringLiteral("--no-playlist"), "-f",
                 QString::fromUtf8(kFormat), "--print",
                 QString::fromUtf8(kPrint), page.toString(QUrl::FullyEncoded)});
  while (!process.waitForFinished(200)) {
    if (process.state() == QProcess::NotRunning) break;
    if (generation != wanted) {
      process.kill();
      process.waitForFinished();
      return run;
    }
  }
  run.out = QString::fromUtf8(process.readAllStandardOutput());
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    run.error = errorIn(QString::fromUtf8(process.readAllStandardError()));
  }
  return run;
}

#endif

}  // namespace

LinkResolver::LinkResolver(QObject* parent) : QObject(parent) {
  pool_.setMaxThreadCount(1);
  settings_.beginGroup("linkresolver");
}

LinkResolver::~LinkResolver() {
  cancel();
  pool_.waitForDone();  // A resolve in progress posts back to this.
}

bool LinkResolver::isPage(const QUrl& url) {
  const QString scheme = url.scheme();
  return (scheme == QLatin1String("http") ||
          scheme == QLatin1String("https")) &&
         mediaKindOf(PlaylistModel::nameOf(url)) == MediaKind::kNone;
}

void LinkResolver::resolve(const QUrl& page) {
  cancel();
  const int generation = generation_;
  // yt-dlp goes stale fast (YouTube changes): updated once a day at most.
  const bool update_due =
      settings_.value("updated").toDate() != QDate::currentDate();
  setStatus(tr("Resolving the link…"));
  pool_.start([this, page, generation, update_due] {
    static std::atomic<bool> prepared = false;
    QElapsedTimer clock;
    clock.start();
    if (!prepared) {
      post(generation, tr("Preparing yt-dlp (the first time takes a while)…"));
      const QString error = prepare();
      if (!error.isEmpty()) {
        QMetaObject::invokeMethod(
            this,
            [this, page, error, generation] {
              if (generation != generation_) return;
              setStatus(QString());
              emit failed(page, error);
            },
            Qt::QueuedConnection);
        return;
      }
      prepared = true;
      qInfo("yt-dlp: prepared in %lld ms", clock.restart());
      if (update_due) {
        post(generation, tr("Updating yt-dlp…"));
        const QString error = update();
        qInfo("yt-dlp: update %s in %lld ms, version %s",
              error.isEmpty() ? "done" : qPrintable(error), clock.restart(),
              qPrintable(version()));
        if (error.isEmpty()) {
          QMetaObject::invokeMethod(
              this,
              [this] { settings_.setValue("updated", QDate::currentDate()); },
              Qt::QueuedConnection);
        }
      }
    }
    if (generation != generation_) return;
    post(generation, tr("Resolving the link…"));
#ifdef Q_OS_ANDROID
    const Run run = execute(page, QStringLiteral("resolve-%1").arg(generation));
#else
    const Run run = execute(page, generation_, generation);
#endif
    if (generation != generation_) return;  // Cancelled.

    Stream stream;
    stream.page = page;
    QString error = run.error;
    if (error.isEmpty()) {
      const std::string json = run.out.trimmed().toStdString();
      const auto info = rfl::json::read<Info>(json);
      if (!info) {
        error = translate("yt-dlp's answer wasn't readable: %1")
                    .arg(QString::fromStdString(info.error().what()));
      } else if (!info->url || info->url->empty()) {
        error = translate("yt-dlp found nothing to play.");
      } else {
        stream.url = QUrl(QString::fromStdString(*info->url));
        stream.title = QString::fromStdString(info->title.value_or(""));
        if (info->duration) stream.duration_ms = qint64(*info->duration * 1000);
        stream.thumbnail =
            QUrl(QString::fromStdString(info->thumbnail.value_or("")));
        qInfo("yt-dlp: resolved in %lld ms: format %s (%s) on %s",
              clock.elapsed(), info->format_id.value_or("?").c_str(),
              info->protocol.value_or("?").c_str(),
              qPrintable(stream.url.host()));
      }
    }
    QMetaObject::invokeMethod(
        this,
        [this, stream, error, generation] {
          if (generation != generation_) return;
          setStatus(QString());
          if (error.isEmpty()) {
            emit resolved(stream);
          } else {
            emit failed(stream.page, error);
          }
        },
        Qt::QueuedConnection);
  });
}

void LinkResolver::cancel() {
  const int old = generation_++;
#ifdef Q_OS_ANDROID
  if (pool_.activeThreadCount() > 0) {
    destroy(QStringLiteral("resolve-%1").arg(old));
  }
#else
  Q_UNUSED(old)
#endif
  pool_.clear();
  setStatus(QString());
}

void LinkResolver::setStatus(const QString& status) {
  if (status == status_) return;
  status_ = status;
  emit statusChanged();
}

void LinkResolver::post(int generation, const QString& status) {
  QMetaObject::invokeMethod(
      this,
      [this, generation, status] {
        if (generation == generation_) setStatus(status);
      },
      Qt::QueuedConnection);
}
