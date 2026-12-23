// SPDX-License-Identifier: BSD-3-Clause

#include "tagapi.h"

#include <QFile>
#include <QTemporaryDir>
#include <QUrlQuery>
#include <cstdint>
#include <rfl/json.hpp>
#include <string>
#include <vector>

#include "filefetch.h"
#include "threadsafety.h"
#include "webaddresses.h"

namespace owl::connection::gallery::tagapi {

namespace {

/** A tag of tag_info: its name and its type. */
struct ApiTag {
  std::string tag;
  /** artist, character, copyright, metadata, or tag (a general one). */
  std::string type;
};

/**
 * A post of the API's answer (reflect-cpp), the fields read; the rest is
 * ignored. Its file's md5 is `hash` there.
 */
struct ApiPost {
  std::int64_t id = 0;
  std::string hash;
  std::string rating;
  std::string source;
  std::string file_url;
  std::vector<ApiTag> tag_info;
};

/**
 * The post as gallery-dl's .json writes it (tags_<type>, each a list of
 * names with spaces): postInfoFromJson() reads it, so a type maps to its
 * namespace in one place.
 */
struct GalleryDlJson {
  std::string category;
  std::string id;
  std::string md5;
  std::string rating;
  std::string source;
  std::string file_url;
  std::string tags_artist;
  std::string tags_character;
  std::string tags_copyright;
  std::string tags_metadata;
  std::string tags_general;
};

/** The API's address a test set; guarded, the workers read it. */
struct Store {
  owl::core::Mutex mutex;
  QUrl url OWL_GUARDED_BY(mutex);
};

Store& store() {
  static Store kept;
  return kept;
}

void append(std::string& list, const std::string& name) {
  if (!list.empty()) list += ' ';
  list += name;
}

/** The gallery-dl list a tag of type goes to: an unknown type, general. */
std::string& listFor(GalleryDlJson& post, const std::string& type) {
  if (type == "artist") return post.tags_artist;
  if (type == "character") return post.tags_character;
  if (type == "copyright") return post.tags_copyright;
  if (type == "metadata") return post.tags_metadata;
  return post.tags_general;
}

}  // namespace

QUrl apiUrl() {
  Store& kept = store();
  const owl::core::MutexLocker lock(&kept.mutex);
  return kept.url.isEmpty() ? QUrl(QStringLiteral(OWL_RULE34_API_URL))
                            : kept.url;
}

void setApiUrl(const QUrl& url) {
  Store& kept = store();
  const owl::core::MutexLocker lock(&kept.mutex);
  kept.url = url;
}

QUrl requestUrl(const QString& id, const QString& md5,
                const BoardLogin& login) {
  if (login.apiKey.isEmpty() || (id.isEmpty() && md5.isEmpty())) return {};
  QUrlQuery query;
  query.addQueryItem(QStringLiteral("page"), QStringLiteral("dapi"));
  query.addQueryItem(QStringLiteral("s"), QStringLiteral("post"));
  query.addQueryItem(QStringLiteral("q"), QStringLiteral("index"));
  query.addQueryItem(QStringLiteral("json"), QStringLiteral("1"));
  query.addQueryItem(QStringLiteral("fields"), QStringLiteral("tag_info"));
  if (!id.isEmpty()) {
    query.addQueryItem(QStringLiteral("id"), id);
  } else {
    query.addQueryItem(QStringLiteral("tags"), QStringLiteral("md5:") + md5);
  }
  query.addQueryItem(QStringLiteral("api_key"), login.apiKey);
  query.addQueryItem(QStringLiteral("user_id"), login.userId);
  QUrl url = apiUrl();
  url.setQuery(query);
  return url;
}

std::optional<owl::library::post::PostInfo> postFromAnswer(
    const QByteArray& json) {
  const auto read =
      rfl::json::read<std::vector<ApiPost>, rfl::DefaultIfMissing>(
          json.toStdString());
  if (!read || read->empty()) return std::nullopt;
  const ApiPost& found = read->front();
  if (found.id <= 0 || found.tag_info.empty()) return std::nullopt;
  GalleryDlJson post{.category = "rule34",
                     .id = std::to_string(found.id),
                     .md5 = found.hash,
                     .rating = found.rating,
                     .source = found.source,
                     .file_url = found.file_url};
  for (const ApiTag& tag : found.tag_info) {
    if (!tag.tag.empty()) append(listFor(post, tag.type), tag.tag);
  }
  const QString id = QString::number(found.id);
  return owl::library::post::postInfoFromJson(
      QByteArray::fromStdString(rfl::json::write(post)),
      owl::library::post::postUrlFor(QStringLiteral("rule34"), id));
}

Lookup lookUp(const QString& id, const QString& md5, const BoardLogin& login) {
  Lookup found;
  const QUrl url = requestUrl(id, md5, login);
  if (url.isEmpty()) {
    found.error = QStringLiteral("no API key, or nothing to look up");
    return found;
  }
  // A file of its own each time: filefetch appends to what one holds.
  const QTemporaryDir dir;
  if (!dir.isValid()) {
    found.error = QStringLiteral("no temporary folder");
    return found;
  }
  const QString answer = dir.filePath(QStringLiteral("answer.json"));
  const owl::connection::web::filefetch::Result fetched =
      owl::connection::web::filefetch::fetch(url, answer, QUrl(), {});
  if (!fetched.error.isEmpty()) {
    found.error = fetched.error;
    return found;
  }
  QFile file(answer);
  // An empty answer leaves no file: no such post.
  if (file.open(QIODevice::ReadOnly))
    found.post = postFromAnswer(file.readAll());
  return found;
}

}  // namespace owl::connection::gallery::tagapi
