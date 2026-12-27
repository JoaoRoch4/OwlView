// SPDX-License-Identifier: BSD-3-Clause
#ifndef SITELIMITS_H
#define SITELIMITS_H

#include <QHash>
#include <QString>

/**
 * @file
 * Prioritize downloads' limit per site: a site that refuses (HTTP 429, a
 * Cloudflare challenge) gets half the connections it had, at least one, for
 * the rest of the run; the download that was refused goes back in the queue.
 */
namespace owl::jobs {

/** How many downloads each site takes at once. Not thread-safe: the
 * DownloadManager holds it under its lock. */
class SiteLimits {
 public:
  /** The limit of host; kPythonCap until it refused. */
  [[nodiscard]] int limitOf(const QString& host) const;
  /** Whether one more may open on host, with openForHost open there. */
  [[nodiscard]] bool allows(const QString& host, int openForHost) const;
  /** host refused with openForHost open: its limit drops to half that, at
   * least 1. It only drops. */
  void refused(const QString& host, int openForHost);
  /** Every site back to kPythonCap, for the next run. */
  void clear();

 private:
  QHash<QString, int> limits_;
};

/** Whether error is a site's refusal of too many requests (429, a
 * Cloudflare challenge), not a failure of the download itself. */
[[nodiscard]] bool isRefusal(const QString& error);

}  // namespace owl::jobs

#endif  // SITELIMITS_H
