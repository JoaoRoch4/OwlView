// SPDX-License-Identifier: BSD-3-Clause

#include "boardlogins.h"

#include <QMutexLocker>
#include <QRegularExpression>
#include <rfl/json.hpp>
#include <string>
#include <vector>

namespace owl::connection::gallery {

// boards.json (reflect-cpp): one entry per board. In a named namespace:
// reflect-cpp can't read a struct without linkage as another's field.
namespace boards_json {
struct SavedBoard {
  std::string site;
  std::string api_key;
  std::string user_id;
  std::string cookie;
  std::string user_agent;
};
struct SavedBoards {
  std::vector<SavedBoard> boards;
};
}  // namespace boards_json

namespace {

BoardLogins* current = nullptr;

}  // namespace

std::optional<std::pair<QString, QString>> parseApiKeyLine(
    const QString& text) {
  static const QRegularExpression kKey(
      QStringLiteral("api_key=([0-9a-f]{32,})"),
      QRegularExpression::CaseInsensitiveOption);
  static const QRegularExpression kUser(QStringLiteral("user_id=(\\d+)"));
  const QRegularExpressionMatch key = kKey.match(text);
  const QRegularExpressionMatch user = kUser.match(text);
  if (!key.hasMatch() || !user.hasMatch()) return std::nullopt;
  return std::pair{key.captured(1), user.captured(1)};
}

std::optional<QString> parseCookieHeader(const QString& text) {
  QString header = text.trimmed();
  if (header.startsWith(QStringLiteral("Cookie:"), Qt::CaseInsensitive)) {
    header = header.mid(7).trimmed();
  }
  if (!header.contains(QStringLiteral("user_id=")) ||
      !header.contains(QStringLiteral("pass_hash="))) {
    return std::nullopt;
  }
  return header;
}

BoardLogins::BoardLogins(QObject* parent)
    : QObject(parent), state_(QStringLiteral("boards.json")) {
  state_.setPrivate(true);
  {
    const QMutexLocker lock(&mutex_);
    logins_.clear();
    if (state_.exists()) {
      const auto read =
          rfl::json::read<boards_json::SavedBoards, rfl::DefaultIfMissing>(
              state_.load().toStdString());
      if (read) {
        for (const boards_json::SavedBoard& board : read->boards) {
          logins_.insert(QString::fromStdString(board.site),
                         BoardLogin{QString::fromStdString(board.api_key),
                                    QString::fromStdString(board.user_id),
                                    QString::fromStdString(board.cookie),
                                    QString::fromStdString(board.user_agent)});
        }
      } else {
        state_.setAside();
      }
    }
  }
  state_.setSnapshot([this] {
    boards_json::SavedBoards saved;
    {
      const QMutexLocker lock(&mutex_);
      for (auto it = logins_.cbegin(); it != logins_.cend(); ++it) {
        saved.boards.push_back(
            {it.key().toStdString(), it->apiKey.toStdString(),
             it->userId.toStdString(), it->cookie.toStdString(),
             it->userAgent.toStdString()});
      }
    }
    return owl::core::StateFile::Serializer([saved = std::move(saved)] {
      return QByteArray::fromStdString(rfl::json::write(saved));
    });
  });
  current = this;
}

BoardLogins::~BoardLogins() {
  state_.flushAndWait();
  if (current == this) current = nullptr;
}

BoardLogins* BoardLogins::instance() { return current; }

bool BoardLogins::setApiKey(const QString& site, const QString& line) {
  const auto key = parseApiKeyLine(line);
  if (!key) return false;
  {
    const QMutexLocker lock(&mutex_);
    BoardLogin& login = logins_[site];
    login.apiKey = key->first;
    login.userId = key->second;
  }
  state_.markDirty();
  emit changed();
  return true;
}

bool BoardLogins::setCookie(const QString& site, const QString& text) {
  const auto header = parseCookieHeader(text);
  if (!header) return false;
  {
    const QMutexLocker lock(&mutex_);
    logins_[site].cookie = *header;
  }
  state_.markDirty();
  emit changed();
  return true;
}

void BoardLogins::clearApiKey(const QString& site) {
  {
    const QMutexLocker lock(&mutex_);
    if (!logins_.contains(site)) return;
    logins_[site].apiKey.clear();
    logins_[site].userId.clear();
  }
  state_.markDirty();
  emit changed();
}

void BoardLogins::clearCookie(const QString& site) {
  {
    const QMutexLocker lock(&mutex_);
    if (!logins_.contains(site)) return;
    logins_[site].cookie.clear();
    logins_[site].userAgent.clear();
  }
  state_.markDirty();
  emit changed();
}

bool BoardLogins::hasApiKey(const QString& site) const {
  const QMutexLocker lock(&mutex_);
  return !logins_.value(site).apiKey.isEmpty();
}

bool BoardLogins::hasCookie(const QString& site) const {
  const QMutexLocker lock(&mutex_);
  return !logins_.value(site).cookie.isEmpty();
}

BoardLogin BoardLogins::loginFor(const QString& site) const {
  const QMutexLocker lock(&mutex_);
  return logins_.value(site);
}

}  // namespace owl::connection::gallery

#include "moc_boardlogins.cpp"  // IWYU pragma: keep
