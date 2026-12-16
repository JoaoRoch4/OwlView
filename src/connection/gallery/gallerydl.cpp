// SPDX-License-Identifier: BSD-3-Clause

#include "gallerydl.h"

#include <signal.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QProcess>
#include <QSet>
#include <optional>
#include <rfl/json.hpp>
#include <string>

#include "applogcalls.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

#include "addresses.h"
#include "ytdlp.h"
#endif

namespace owl::connection::gallery::gallerydl {
// gallery-dl's -c file (reflect-cpp): the API key and the User-Agent. In a
// named namespace: reflect-cpp can't read a struct without linkage as
// another's field.
namespace config {
struct Rule34Login {
  rfl::Rename<"api-key", std::string> api_key;
  rfl::Rename<"user-id", std::string> user_id;
};
struct Extractor {
  rfl::Rename<"user-agent", std::optional<std::string>> user_agent;
  std::optional<Rule34Login> rule34;
};
struct Config {
  Extractor extractor;
};
}  // namespace config

namespace {

using config::Config;
using config::Rule34Login;

constexpr char kConfig[] = "config.json";
constexpr char kCookies[] = "cookies.txt";

QMutex mutex;
QSet<QString> cancelled;
#ifndef Q_OS_ANDROID
QHash<QString, qint64> pids; /**< The runs under way, by process id. */
#endif

/** A file only its owner reads (600) before anything is written in it. */
bool writePrivate(const QString& path, const QByteArray& bytes) {
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
  file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
  return file.write(bytes) == bytes.size();
}

/** The cookie header as a Netscape cookies.txt for host's domain. */
QByteArray cookiesFile(const QString& header, const QString& host) {
  QString domain = host;
  if (domain.startsWith(QStringLiteral("www."))) domain.remove(0, 4);
  QByteArray out = "# Netscape HTTP Cookie File\n";
  for (const QString& pair :
       header.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
    const qsizetype equals = pair.indexOf(QLatin1Char('='));
    if (equals <= 0) continue;
    out += QStringLiteral(".%1\tTRUE\t/\tTRUE\t0\t%2\t%3\n")
               .arg(domain, pair.left(equals).trimmed(),
                    pair.mid(equals + 1).trimmed())
               .toUtf8();
  }
  return out;
}

/** gallery-dl's arguments; login's secrets written beside them, in dir. */
QStringList argumentsFor(const QUrl& post, const QString& dir,
                         bool metadataOnly, const BoardLogin& login) {
  // tags=false, gallery-dl's default, said here so it never turns true:
  // true reads the post's page for each tag's type, which Cloudflare
  // challenges; false keeps to rule34's API (the user, 2026-12-14: "Com o
  // tags true ele tenta acessar o site direto e o tags false ele usa a
  // API", "Eu levei uma tarde inteira para descobrir esse tags igual a
  // falso"). The types come from the API (tagapi::lookUp()).
  QStringList args{QStringLiteral("-o"), QStringLiteral("tags=false"),
                   QStringLiteral("--write-metadata"), QStringLiteral("-D"),
                   dir};
  if (metadataOnly) args << QStringLiteral("--no-download");
  if (!login.apiKey.isEmpty() || !login.userAgent.isEmpty()) {
    Config config;
    if (!login.userAgent.isEmpty()) {
      config.extractor.user_agent = login.userAgent.toStdString();
    }
    if (!login.apiKey.isEmpty()) {
      config.extractor.rule34 =
          Rule34Login{login.apiKey.toStdString(), login.userId.toStdString()};
    }
    const QString path = QDir(dir).filePath(QLatin1String(kConfig));
    if (writePrivate(path,
                     QByteArray::fromStdString(rfl::json::write(config)))) {
      args << QStringLiteral("-c") << path;
    }
  }
  if (!login.cookie.isEmpty()) {
    const QString path = QDir(dir).filePath(QLatin1String(kCookies));
    if (writePrivate(path, cookiesFile(login.cookie, post.host()))) {
      args << QStringLiteral("--cookies") << path;
    }
  }
  args << post.toString(QUrl::FullyEncoded);
  return args;
}

/** The files it left in dir: the downloads, the first one's .json. */
void collect(const QString& dir, Run& run) {
  const QDir folder(dir);
  for (const QString& name : folder.entryList(QDir::Files, QDir::Name)) {
    if (name.endsWith(QStringLiteral(".json"))) continue;
    run.files.append(folder.filePath(name));
  }
  const QStringList jsons =
      folder.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
  if (!run.files.isEmpty() &&
      QFileInfo::exists(run.files.front() + QStringLiteral(".json"))) {
    run.metadata = run.files.front() + QStringLiteral(".json");
  } else if (!jsons.isEmpty()) {
    run.metadata = folder.filePath(jsons.front());
  }
}

/** gallery-dl's own words for what went wrong: its last error line. */
QString errorOf(const QString& output) {
  const QStringList lines = output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
  for (qsizetype i = lines.size() - 1; i >= 0; --i) {
    if (lines[i].contains(QStringLiteral("error"), Qt::CaseInsensitive)) {
      return lines[i].trimmed();
    }
  }
  return lines.isEmpty() ? QStringLiteral("gallery-dl failed")
                         : lines.back().trimmed();
}

struct Exit {
  int code = -1;
  QString output;
};

#ifdef Q_OS_ANDROID
/**
 * GalleryDl.kt runs youtubedl-android's Python on the app's gallery-dl zip,
 * once ytdlp::prepare() has unpacked that Python. It answers
 * `<exit code>\n<output>`.
 */
Exit execute(const QStringList& args, const QString& processId) {
  if (const QString error = owl::connection::web::ytdlp::prepare({});
      !error.isEmpty()) {
    return {-1, error};
  }
  QJniObject list("java/util/ArrayList");
  for (const QString& arg : args) {
    list.callMethod<jboolean>("add", "(Ljava/lang/Object;)Z",
                              QJniObject::fromString(arg).object());
  }
  QJniEnvironment env;
  const QString answer =
      QJniObject::callStaticObjectMethod(
          OWL_JNI_CLASS("GalleryDl"), "run",
          "(Landroid/content/Context;Ljava/util/List;Ljava/lang/String;)"
          "Ljava/lang/String;",
          QNativeInterface::QAndroidApplication::context().object(),
          list.object(), QJniObject::fromString(processId).object<jstring>())
          .toString();
  if (env.checkAndClearExceptions() || answer.isEmpty()) {
    return {-1, QStringLiteral("gallery-dl didn't run")};
  }
  const qsizetype line = answer.indexOf(QLatin1Char('\n'));
  return {answer.left(line).toInt(), answer.mid(line + 1)};
}
#else
Exit execute(const QStringList& args, const QString& processId) {
  QProcess process;
  process.setProgram(qEnvironmentVariable("MEDIAPLAYER_GALLERYDL",
                                          QStringLiteral("gallery-dl")));
  process.setArguments(args);
  process.setProcessChannelMode(QProcess::MergedChannels);
  process.start();
  if (!process.waitForStarted()) {
    return {-1, QStringLiteral("gallery-dl didn't start: ") +
                    process.errorString()};
  }
  {
    const QMutexLocker lock(&mutex);
    pids.insert(processId, process.processId());
    // A cancel() that came before the pid was known.
    if (cancelled.contains(processId)) process.kill();
  }
  process.waitForFinished(-1);
  {
    const QMutexLocker lock(&mutex);
    pids.remove(processId);
  }
  const int code =
      process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
  return {code, QString::fromUtf8(process.readAll())};
}
#endif

}  // namespace

Run run(const QUrl& post, const QString& dir, bool metadataOnly,
        const QString& processId, const BoardLogin& login) {
  QDir().mkpath(dir);
  {
    const QMutexLocker lock(&mutex);
    cancelled.remove(processId);
  }
  const Exit exit =
      execute(argumentsFor(post, dir, metadataOnly, login), processId);
  // The secrets go as soon as gallery-dl is done with them.
  QFile::remove(QDir(dir).filePath(QLatin1String(kConfig)));
  QFile::remove(QDir(dir).filePath(QLatin1String(kCookies)));
  Run run;
  bool was_cancelled = false;
  {
    const QMutexLocker lock(&mutex);
    was_cancelled = cancelled.remove(processId);
  }
  if (was_cancelled) {
    run.error = QStringLiteral("Cancelled");
    return run;
  }
  if (exit.code != 0) {
    run.error = errorOf(exit.output);
    return run;
  }
  collect(dir, run);
  // Exit 0 and nothing left: what gallery-dl said, for the log (the
  // download's line only said "gallery-dl brought no file", 2026-12-15).
  if (!metadataOnly && run.files.isEmpty()) {
    owl::core::applog::info(
        owl::core::applog::kJobs, "gallery-dl: no file for {}; it said: {}",
        post.toString(),
        exit.output.trimmed().isEmpty() ? QStringLiteral("nothing")
                                        : errorOf(exit.output));
  }
  return run;
}

void cancel(const QString& processId) {
  const QMutexLocker lock(&mutex);
  cancelled.insert(processId);
#ifdef Q_OS_ANDROID
  QJniObject::callStaticMethod<void>(OWL_JNI_CLASS("GalleryDl"), "cancel",
                                     processId);
#else
  // From another thread than the run's: the process by its pid, not the
  // QProcess, which belongs to the run's thread.
  if (const qint64 pid = pids.value(processId); pid > 0) {
    ::kill(static_cast<pid_t>(pid), SIGKILL);
  }
#endif
}

}  // namespace owl::connection::gallery::gallerydl
