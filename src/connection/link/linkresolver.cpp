// SPDX-License-Identifier: BSD-3-Clause

#include "linkresolver.h"

#include <owl/external/qt/async/thread.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QList>
#include <QMetaObject>
#include <QStringList>
#include <memory>

#include "applogcalls.h"
#include "listpages.h"
#include "mediaentry.h"
#include "mediakind.h"
#include "ytdlp.h"
#include "ytdlpattempts.h"

namespace owl::connection::link {

namespace {

/** For processId(): two resolvers may work at once. */
std::atomic<int> g_resolvers = 0;

QString translate(const char* text) {
  return QCoreApplication::translate("owl::connection::link::LinkResolver",
                                     text);
}

}  // namespace

LinkResolver::LinkResolver(QObject* parent)
    : QObject(parent),
      number_(++g_resolvers),
      own_kinds_(std::make_unique<LinkKinds>()),
      kinds_(*own_kinds_) {
  pool_.setMaxThreadCount(1);
}

LinkResolver::LinkResolver(LinkKinds& kinds, QObject* parent)
    : QObject(parent), number_(++g_resolvers), kinds_(kinds) {
  pool_.setMaxThreadCount(1);
}

LinkResolver::~LinkResolver() {
  cancel();
  pool_.waitForDone();  // A resolve in progress posts back to this.
}

QString LinkResolver::processId(int generation) const {
  return QStringLiteral("resolve-%1-%2").arg(number_).arg(generation);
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

void LinkResolver::resolve(const QUrl& page, bool apart) {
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
      pool_, "link resolve", [this, page, generation, attempts, apart] {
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
        if (isListPage(page)) {
          const auto list = listPages(page, processId(generation));
          if (generation != generation_) return;  // Cancelled.
          if (!list) {
            fail(list.error());
            return;
          }
          QMetaObject::invokeMethod(
              this,
              [this, page, list = *list, generation] {
                if (generation != generation_) return;
                setStatus(QString());
                emit listed(page, list);
              },
              Qt::QueuedConnection);
          return;
        }
        owl::connection::web::ytdlp::Run run;
        qsizetype i = 0;
        for (; i < attempts.size(); ++i) {
          QStringList options = attempts[i].options;
          options << QStringLiteral("--no-playlist") << QStringLiteral("-f")
                  << owl::connection::web::ytdlp::playerFormat(
                         page, attempts[i], apart)
                  << QStringLiteral("--print")
                  << QString::fromUtf8(kAnswerPrint);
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

        const auto answer = readAnswer(run.out);
        if (!answer) {
          fail(answer.error());
          return;
        }
        const Stream stream{.page = page,
                            .url = answer->url,
                            .audio = answer->audio,
                            .title = answer->title,
                            .duration_ms = answer->duration_ms,
                            .thumbnail = answer->thumbnail,
                            .artist = answer->artist,
                            .challenge_solved = attempts[i].solves_challenge};
        const bool learnt_challenge = i > 0 && attempts[i].solves_challenge;
        const bool direct = answer->direct;
        owl::core::applog::info(
            owl::core::applog::kWeb,
            "yt-dlp: resolved in {} ms: format {} ({}) on {}", clock.elapsed(),
            answer->format, answer->protocol, stream.url.host());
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
