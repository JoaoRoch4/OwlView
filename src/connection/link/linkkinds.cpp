// SPDX-License-Identifier: BSD-3-Clause

#include "linkkinds.h"

#include <QDateTime>
#include <QStringList>
#include <cstdint>
#include <map>
#include <rfl/DefaultIfMissing.hpp>
#include <rfl/json.hpp>
#include <string>

#include "linkname.h"
#include "mediakind.h"
#include "ytdlpattempts.h"

namespace owl::connection::link {

namespace {

/**
 * What links.json holds: per key, "direct" or "challenge" and when it was
 * learnt. A page is the default, so it isn't kept.
 */
struct SavedLinkKind {
  std::string kind;
  int64_t at = 0;
};
using SavedLinkKinds = std::map<std::string, SavedLinkKind>;

constexpr char kDirect[] = "direct";
constexpr char kChallenge[] = "challenge";

}  // namespace

LinkKinds::LinkKinds(QObject* parent)
    : QObject(parent),
      now_([] { return QDateTime::currentSecsSinceEpoch(); }),
      file_(QStringLiteral("links.json"), QStandardPaths::CacheLocation) {
  // Read once, on the GUI thread; a file that can't be read is set aside (a
  // cache: nothing is lost but time).
  if (file_.exists()) {
    const auto saved = rfl::json::read<SavedLinkKinds, rfl::DefaultIfMissing>(
        file_.load().toStdString());
    if (saved) {
      for (const auto& [key, value] : *saved) {
        const Kind kind = value.kind == kDirect      ? Kind::kDirect
                          : value.kind == kChallenge ? Kind::kChallenge
                                                     : Kind::kPage;
        if (kind != Kind::kPage) {
          learnt_.insert(QString::fromStdString(key), {kind, value.at});
        }
      }
    } else {
      file_.setAside();
    }
  }
  // A copy on the GUI thread; the JSON is made on the writing thread.
  file_.setSnapshot([this] {
    SavedLinkKinds state;
    for (auto it = learnt_.cbegin(); it != learnt_.cend(); ++it) {
      state.emplace(
          it.key().toStdString(),
          SavedLinkKind{it->kind == Kind::kDirect ? kDirect : kChallenge,
                        it->at});
    }
    return owl::core::StateFile::Serializer([state = std::move(state)] {
      return QByteArray::fromStdString(rfl::json::write(state));
    });
  });
}

LinkKinds::~LinkKinds() = default;

LinkKinds::Kind LinkKinds::kindOf(const QUrl& link) const {
  if (owl::media::formats::mediaKindOf(linkFileName(link)) !=
      owl::media::formats::MediaKind::kNone) {
    return Kind::kDirect;
  }
  const auto learnt = learnt_.constFind(keyOf(link));
  if (learnt == learnt_.cend()) return Kind::kPage;
  if (learnt->kind == Kind::kChallenge &&
      now_() - learnt->at >= kChallengeLifeS) {
    return Kind::kPage;  // Tried again without it.
  }
  return learnt->kind;
}

void LinkKinds::learnDirect(const QUrl& link) { learn(link, Kind::kDirect); }

void LinkKinds::learnChallenge(const QUrl& link) {
  learn(link, Kind::kChallenge);
}

void LinkKinds::forget(const QUrl& link) {
  if (learnt_.remove(keyOf(link)) > 0) file_.markDirty();
}

QString LinkKinds::keyOf(const QUrl& link) {
  if (owl::connection::web::ytdlp::isYoutube(link)) {
    return QStringLiteral("youtube");
  }
  const QStringList folders =
      link.path(QUrl::FullyDecoded).split(u'/', Qt::SkipEmptyParts);
  const QString host = link.host().toLower();
  return folders.isEmpty() ? host : host + u'/' + folders.first();
}

void LinkKinds::setClockForTesting(std::function<qint64()> now) {
  now_ = std::move(now);
}

void LinkKinds::learn(const QUrl& link, Kind kind) {
  learnt_.insert(keyOf(link), {kind, now_()});
  file_.markDirty();
}

}  // namespace owl::connection::link

#include "moc_linkkinds.cpp"  // IWYU pragma: keep
