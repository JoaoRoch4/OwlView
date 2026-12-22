// SPDX-License-Identifier: BSD-3-Clause

#include "linkresolver.h"

#include <owl/external/qt/async/thread.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QList>
#include <QMetaObject>
#include <QStringList>
#include <optional>
#include <rfl/json.hpp>
#include <string>

#include "applogcalls.h"
#include "mediaentry.h"
#include "mediakind.h"
#include "ytdlp.h"
#include "ytdlpattempts.h"

namespace owl::connection::link {

namespace {

/**
 * yt-dlp's --print below, as JSON: any field may be missing or null (a live
 * stream has no duration).
 */
struct Info {
  std::optional<std::string> title;
  std::optional<double> duration;
  std::optional<std::string> url;
  std::optional<std::string> thumbnail;
  std::optional<std::string> format_id;
  std::optional<std::string> protocol;
  std::optional<std::string> extractor;
  /** yt-dlp's generic extractor found a media file at the link itself. */
  std::optional<bool> direct;
};

/**
 * The format comes from ytdlp::playerFormat(): one URL, which the player
 * opens.
 */
constexpr char kPrint[] =
    "%(.{title,duration,url,thumbnail,format_id,protocol,extractor,direct})j";

QString translate(const char* text) {
  return QCoreApplication::translate("owl::connection::link::LinkResolver",
                                     text);
}

QString processId(int generation) {
  return QStringLiteral("resolve-%1").arg(generation);
}

}  // namespace

LinkResolver::LinkResolver(QObject* parent) : QObject(parent) {
  pool_.setMaxThreadCount(1);
}

LinkResolver::~LinkResolver() {
  cancel();
  pool_.waitForDone();  // A resolve in progress posts back to this.
}

bool LinkResolver::needsResolving(const QUrl& url) const {
  return isPage(url) && kinds_.kindOf(url) != LinkKinds::Kind::kDirect;
}

bool LinkResolver::isPage(const QUrl& url) {
  const QString scheme = url.scheme();
  return (scheme == QLatin1String("http") ||
          scheme == QLatin1String("https")) &&
         owl::media::formats::mediaKindOf(
             owl::library::database::sources::nameOf(url)) ==
             owl::media::formats::MediaKind::kNone;
}

void LinkResolver::resolve(const QUrl& page) {
  cancel();
  const int generation = generation_;
  setStatus(tr("Resolving the link…"));
  // YouTube first without its JS challenge, then with it when that fails
  // the way the challenge can fix (ytdlpattempts.h); straight with it once
  // learnt to be needed (LinkKinds). Other sites once.
  QList<owl::connection::web::ytdlp::Attempt> attempts =
      owl::connection::web::ytdlp::attemptsFor(page);
  if (kinds_.kindOf(page) == LinkKinds::Kind::kChallenge &&
      attempts.size() > 1) {
    attempts.removeIf([](const owl::connection::web::ytdlp::Attempt& attempt) {
      return !attempt.solves_challenge;
    });
  }
  owl::external::qt::async::start(
      pool_, "link resolve", [this, page, generation, attempts] {
        const auto fail = [this, page, generation](const QString& error) {
          QMetaObject::invokeMethod(
              this,
              [this, page, error, generation] {
                if (generation != generation_) return;
                setStatus(QString());
                emit failed(page, error);
              },
              Qt::QueuedConnection);
        };
        const QString error = owl::connection::web::ytdlp::prepare(
            [this, generation](const QString& status) {
              post(generation, status);
            });
        if (!error.isEmpty()) {
          fail(error);
          return;
        }
        if (generation != generation_) return;
        post(generation, tr("Resolving the link…"));
        QElapsedTimer clock;
        clock.start();
        owl::connection::web::ytdlp::Run run;
        qsizetype i = 0;
        for (; i < attempts.size(); ++i) {
          QStringList options = attempts[i].options;
          options << QStringLiteral("--no-playlist") << QStringLiteral("-f")
                  << owl::connection::web::ytdlp::playerFormat(page,
                                                               attempts[i])
                  << QStringLiteral("--print") << QString::fromUtf8(kPrint);
          run = owl::connection::web::ytdlp::run(page, options,
                                                 processId(generation));
          if (generation != generation_) return;  // Cancelled.
          if (run.error.isEmpty() || i + 1 == attempts.size() ||
              !owl::connection::web::ytdlp::worthRetrying(run.error)) {
            break;
          }
          owl::core::applog::info(
              owl::core::applog::kWeb,
              "yt-dlp: {}; again, with YouTube's challenge solved",
              run.error.left(200));
        }
        if (!run.error.isEmpty()) {
          fail(run.error);
          return;
        }

        const std::string json = run.out.trimmed().toStdString();
        const auto info = rfl::json::read<Info>(json);
        if (!info) {
          fail(translate("yt-dlp's answer wasn't readable: %1")
                   .arg(QString::fromStdString(info.error().what())));
          return;
        }
        if (!info->url || info->url->empty()) {
          fail(translate("yt-dlp found nothing to play."));
          return;
        }
        Stream stream;
        stream.page = page;
        stream.url = QUrl(QString::fromStdString(*info->url));
        stream.title = QString::fromStdString(info->title.value_or(""));
        if (info->duration) {
          stream.duration_ms = static_cast<qint64>(*info->duration * 1000);
        }
        stream.thumbnail =
            QUrl(QString::fromStdString(info->thumbnail.value_or("")));
        stream.challenge_solved = attempts[i].solves_challenge;
        const bool learnt_challenge = i > 0 && attempts[i].solves_challenge;
        const bool direct = info->direct.value_or(false) &&
                            info->extractor.value_or("") == "generic";
        owl::core::applog::info(
            owl::core::applog::kWeb,
            "yt-dlp: resolved in {} ms: format {} ({}) on {}", clock.elapsed(),
            info->format_id.value_or("?").c_str(),
            info->protocol.value_or("?").c_str(), stream.url.host());
        QMetaObject::invokeMethod(
            this,
            [this, stream, generation, learnt_challenge, direct] {
              if (generation != generation_) return;
              // What this resolve taught, for the next link of the site.
              if (learnt_challenge) {
                kinds_.learnChallenge(stream.page);
              } else if (direct) {
                kinds_.learnDirect(stream.page);
              } else if (!stream.challenge_solved) {
                kinds_.forget(stream.page);  // YouTube took it without.
              }
              setStatus(QString());
              emit resolved(stream);
            },
            Qt::QueuedConnection);
      });
}

void LinkResolver::cancel() {
  const int old = generation_++;
  if (pool_.activeThreadCount() > 0) {
    owl::connection::web::ytdlp::cancel(processId(old));
  }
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

}  // namespace owl::connection::link

#include "moc_linkresolver.cpp"  // IWYU pragma: keep
