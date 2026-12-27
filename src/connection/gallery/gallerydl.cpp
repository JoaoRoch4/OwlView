// SPDX-License-Identifier: BSD-3-Clause

#include "gallerydl.h"

#include <owl/async/process.h>

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <optional>
#include <rfl/json.hpp>
#include <string>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

#include "addresses.h"
#include "ytdlp.h"
#endif

#include "applogcalls.h"
#include "pythonlaunch.h"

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
  bool cancelled = false;
};

/** How run_process's gallery-dl ended: its stdout and stderr in output. */
Exit exitOf(const owl::async::process_result& process) {
  if (!process.spawn_error.empty()) {
    return {.code = -1,
            .output = QStringLiteral("gallery-dl didn't start: ") +
                      QString::fromStdString(process.spawn_error)};
  }
  return {.code = process.signal != 0 ? -1 : process.exit_code,
          .output = QString::fromStdString(process.out),
          .cancelled = process.cancelled};
}

#ifdef Q_OS_ANDROID
/**
 * youtubedl-android's Python on the app's gallery-dl zip (GalleryDl.kt copies
 * it out of the APK), once ytdlp::prepare() has unpacked that Python. The C++
 * opens it (the user, 2026-12-27: "a e b em owl::async::process").
 */
Exit execute(const QStringList& args, const QString& processId) {
  if (const QString error = owl::connection::web::ytdlp::prepare({});
      !error.isEmpty()) {
    return {.code = -1, .output = error};
  }
  QJniEnvironment env;
  const QString zip =
      QJniObject::callStaticObjectMethod(
          OWL_JNI_CLASS("GalleryDl"), "zip",
          "(Landroid/content/Context;)Ljava/lang/String;",
          QNativeInterface::QAndroidApplication::context().object())
          .toString();
  if (env.checkAndClearExceptions() || zip.isEmpty()) {
    return {.code = -1,
            .output = QStringLiteral("gallery-dl's zip is missing")};
  }
  return exitOf(owl::async::run_process(owl::connection::python::galleryDlSpec(
      owl::connection::python::pythonPaths(), zip, args, processId)));
}
#else
Exit execute(const QStringList& args, const QString& processId) {
  owl::async::process_spec spec;
  spec.id = processId.toStdString();
  spec.name = owl::connection::python::kGalleryDlName;
  spec.program =
      QFile::encodeName(qEnvironmentVariable("MEDIAPLAYER_GALLERYDL",
                                             QStringLiteral("gallery-dl")))
          .toStdString();
  for (const QString& arg : args) spec.args.push_back(arg.toStdString());
  spec.merge_err = true;
  return exitOf(owl::async::run_process(spec));
}
#endif

}  // namespace

QString forLog(const QString& output) {
  constexpr qsizetype kLines = 8;
  QStringList lines = output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
  if (lines.size() > kLines) lines = lines.mid(lines.size() - kLines);
  QString shown = lines.join(QLatin1String(" | "));
  // A login's secrets, whatever gallery-dl printed them in (a link's query,
  // a cookie header): the value goes, the name stays.
  static const QRegularExpression secret(
      QStringLiteral("\\b(api_key|user_id|pass_hash|cf_clearance|password|"
                     "token)=[^&;\\s]+"),
      QRegularExpression::CaseInsensitiveOption);
  shown.replace(secret, QStringLiteral("\\1=…"));
  return shown;
}

Run run(const QUrl& post, const QString& dir, bool metadataOnly,
        const QString& processId, const BoardLogin& login) {
  // Stopped before it began, it never opens (owl::async::cancel_process keeps
  // the cancel): forgetting that left the app waiting, as it closed, for a
  // gallery-dl nobody would stop.
  QDir().mkpath(dir);
  QElapsedTimer took;
  took.start();
  const Exit exit =
      execute(argumentsFor(post, dir, metadataOnly, login), processId);
  // The secrets go as soon as gallery-dl is done with them.
  QFile::remove(QDir(dir).filePath(QLatin1String(kConfig)));
  QFile::remove(QDir(dir).filePath(QLatin1String(kCookies)));
  Run run;
  run.output = forLog(exit.output);
  if (exit.cancelled) {
    run.error = QStringLiteral("Cancelled");
    return run;
  }
  if (exit.code != 0) {
    run.error = errorOf(exit.output);
    owl::core::applog::warning(
        owl::core::applog::kJobs, "gallery-dl: {} exited {} after {} ms: {}",
        post.toString(), exit.code, took.elapsed(), run.output);
    return run;
  }
  collect(dir, run);
  if (run.files.isEmpty() && !metadataOnly) {
    owl::core::applog::warning(owl::core::applog::kJobs,
                               "gallery-dl: {} brought no file in {} ms: {}",
                               post.toString(), took.elapsed(), run.output);
  } else {
    owl::core::applog::info(owl::core::applog::kJobs,
                            "gallery-dl: {}: {} files in {} ms",
                            post.toString(), run.files.size(), took.elapsed());
  }
  return run;
}

void cancel(const QString& processId) {
  owl::async::cancel_process(processId.toStdString());
}

}  // namespace owl::connection::gallery::gallerydl
