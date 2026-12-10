// SPDX-License-Identifier: BSD-3-Clause

#ifndef TAGAPI_H
#define TAGAPI_H

#include <QByteArray>
#include <QString>
#include <QUrl>
#include <optional>

#include "gallerydl.h"
#include "posttags.h"

/**
 * rule34's API for a post's tags with their types (`fields=tag_info`): one
 * request with the user's API key, no page. gallery-dl's `tags=true` reads
 * the post's page for the types, and Cloudflare challenges that page for
 * any program (2026-12-10), so the app asks the API instead.
 */
namespace owl::connection::gallery::tagapi {

/** The API's address: OWL_RULE34_API_URL, or a test's server. */
QUrl apiUrl();
/** Sends the requests to url (a test's server); an empty one, the board's. */
void setApiUrl(const QUrl& url);

/**
 * The request for the post id, or, with id empty, for the post whose file
 * has md5, with login's API key. Empty without a key, or without both.
 */
QUrl requestUrl(const QString& id, const QString& md5, const BoardLogin& login);

/**
 * The API's answer (a JSON list of posts) as its first post, the tags by
 * namespace as gallery-dl's .json gives them (postInfoFromJson()). None for
 * an empty list, for text that isn't one (the API's refusal), or for a post
 * without tag_info.
 */
std::optional<owl::library::post::PostInfo> postFromAnswer(
    const QByteArray& json);

/** What lookUp() found. */
struct Lookup {
  std::optional<owl::library::post::PostInfo> post;
  /** Why the request failed; empty when it worked, found or not. */
  QString error;
};

/** requestUrl()'s answer, fetched by libcurl: blocks, for a worker thread. */
Lookup lookUp(const QString& id, const QString& md5, const BoardLogin& login);

}  // namespace owl::connection::gallery::tagapi

#endif  // TAGAPI_H
