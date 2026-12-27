// SPDX-License-Identifier: BSD-3-Clause
#include "sitelimits.h"

#include <QLatin1StringView>
#include <algorithm>

#include "priorityrule.h"

namespace owl::jobs {

int SiteLimits::limitOf(const QString& host) const {
  return limits_.value(host, kPythonCap);
}

bool SiteLimits::allows(const QString& host, int openForHost) const {
  return openForHost < limitOf(host);
}

void SiteLimits::refused(const QString& host, int openForHost) {
  limits_.insert(host, std::min(limitOf(host), std::max(1, openForHost / 2)));
}

void SiteLimits::clear() { limits_.clear(); }

bool isRefusal(const QString& error) {
  // yt-dlp ("HTTP Error 429: Too Many Requests"), gallery-dl ("'429 Too Many
  // Requests'"), curl ("returned error: 429"), and a Cloudflare challenge.
  const auto has = [&error](QLatin1StringView text) {
    return error.contains(text, Qt::CaseInsensitive);
  };
  return has(QLatin1StringView("too many requests")) ||
         has(QLatin1StringView("http error 429")) ||
         has(QLatin1StringView("returned error: 429")) ||
         (has(QLatin1StringView("cloudflare")) &&
          has(QLatin1StringView("challenge")));
}

}  // namespace owl::jobs
