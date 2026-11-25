// SPDX-License-Identifier: BSD-3-Clause

#include "boardlogins.h"

std::optional<std::pair<QString, QString>> parseApiKeyLine(const QString&) {
  return std::nullopt;
}

std::optional<QString> parseCookieHeader(const QString&) {
  return std::nullopt;
}

BoardLogins::BoardLogins(QObject* parent)
    : QObject(parent), state_(QStringLiteral("boards.json")) {}

BoardLogins::~BoardLogins() = default;

BoardLogins* BoardLogins::instance() { return nullptr; }

bool BoardLogins::setApiKey(const QString&, const QString&) { return false; }
bool BoardLogins::setCookie(const QString&, const QString&) { return false; }
void BoardLogins::clearApiKey(const QString&) {}
void BoardLogins::clearCookie(const QString&) {}
bool BoardLogins::hasApiKey(const QString&) const { return false; }
bool BoardLogins::hasCookie(const QString&) const { return false; }
BoardLogin BoardLogins::loginFor(const QString&) const { return {}; }

#include "moc_boardlogins.cpp"  // IWYU pragma: keep
