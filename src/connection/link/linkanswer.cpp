// SPDX-License-Identifier: BSD-3-Clause

#include "linkanswer.h"

#include <QCoreApplication>
#include <QSet>
#include <algorithm>
#include <array>
#include <optional>
#include <rfl/json.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "ytdlpattempts.h"

namespace owl::connection::link {

/**
 * yt-dlp's JSON. Not in the anonymous namespace: reflect-cpp declares, and
 * never defines, conversions to a vector of these, which there warns.
 */
namespace printed {

/** One of the two files yt-dlp would join. */
struct Part {
  std::optional<std::string> url;
  std::optional<std::string> vcodec;
  std::optional<std::string> protocol;
};

/** kAnswerPrint's: any field may be missing or null. */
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
  std::optional<std::vector<Part>> requested_formats;
  std::optional<std::string> album; /**< Only a song of YouTube Music. */
  std::optional<std::string> artist;
  std::optional<std::string> channel;
};

struct Picture {
  std::optional<std::string> url;
};

/** kListPrint's, or kListItselfPrint's: that one has an id, and no url. */
struct Line {
  std::optional<std::string> id;
  std::optional<std::string> url;
  std::optional<std::string> title;
  std::optional<double> duration;
  std::optional<std::vector<Picture>> thumbnails;
  std::optional<std::string> playlist_title;
};

}  // namespace printed

namespace {

QString translate(const char* text) {
  return QCoreApplication::translate("owl::connection::link::LinkResolver",
                                     text);
}

QUrl urlOf(const std::optional<std::string>& url) {
  return QUrl(QString::fromStdString(url.value_or("")));
}

qint64 msOf(const std::optional<double>& seconds) {
  return seconds ? static_cast<qint64>(*seconds * 1000) : -1;
}

bool hasPicture(const printed::Part& part) {
  return part.vcodec.value_or("none") != "none";
}

}  // namespace

const char* const kAnswerPrint =
    "%(.{title,duration,url,thumbnail,format_id,protocol,extractor,direct,"
    "requested_formats,album,artist,channel})j";
const char* const kListPrint =
    "%(.{url,title,duration,thumbnails,playlist_title})j";
const char* const kListItselfPrint = "playlist:%(.{id,title,thumbnails})j";

bool isListPage(const QUrl& page) {
  return owl::connection::web::ytdlp::isYoutube(page) &&
         (page.path() == QLatin1String("/playlist") ||
          page.path().startsWith(QLatin1String("/browse/")));
}

std::expected<LinkAnswer, QString> readAnswer(const QString& output) {
  const auto info =
      rfl::json::read<printed::Info>(output.trimmed().toStdString());
  if (!info) {
    return std::unexpected(
        translate("yt-dlp's answer wasn't readable: %1")
            .arg(QString::fromStdString(info.error().what())));
  }
  LinkAnswer answer;
  answer.url = urlOf(info->url);
  answer.title = QString::fromStdString(info->title.value_or(""));
  answer.duration_ms = msOf(info->duration);
  answer.thumbnail = urlOf(info->thumbnail);
  if (info->album && !answer.thumbnail.isEmpty()) {
    answer.thumbnail.setFragment(QLatin1String(kSquare));
  }
  answer.artist = QString::fromStdString(
      info->artist ? *info->artist : info->channel.value_or(""));
  answer.direct =
      info->direct.value_or(false) && info->extractor.value_or("") == "generic";
  answer.format = QString::fromStdString(info->format_id.value_or("?"));
  answer.protocol = QString::fromStdString(info->protocol.value_or("?"));
  if (info->requested_formats && info->requested_formats->size() == 2) {
    const std::vector<printed::Part>& parts = *info->requested_formats;
    const std::size_t picture = hasPicture(parts[0]) ? 0 : 1;
    answer.url = urlOf(parts[picture].url);
    answer.audio = urlOf(parts[1 - picture].url);
  }
  if (answer.url.isEmpty()) {
    return std::unexpected(translate("yt-dlp found nothing to play."));
  }
  return answer;
}

LinkList readList(const QString& output) {
  // What YouTube calls the ones that are gone, to whoever isn't their owner.
  static constexpr auto kGone =
      std::to_array<std::string_view>({"[Private video]", "[Deleted video]"});
  LinkList list;
  QSet<QUrl> seen;
  for (const QString& text :
       output.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
    const auto line =
        rfl::json::read<printed::Line>(text.trimmed().toStdString());
    if (!line) continue;  // A warning among them.
    if (!line->url) {
      list.title = QString::fromStdString(line->title.value_or(""));
      // An album's list has the cover; a playlist's, its first video.
      if (line->id.value_or("").starts_with("OLAK5uy_") && line->thumbnails &&
          !line->thumbnails->empty()) {
        list.cover = urlOf(line->thumbnails->back().url);
      }
      continue;
    }
    if (list.title.isEmpty()) {
      list.title = QString::fromStdString(line->playlist_title.value_or(""));
    }
    LinkListEntry entry{
        .page = urlOf(line->url),
        .title = QString::fromStdString(line->title.value_or("")),
        .duration_ms = msOf(line->duration),
        .thumbnail = line->thumbnails && !line->thumbnails->empty()
                         ? urlOf(line->thumbnails->back().url)
                         : QUrl()};
    if (entry.page.isEmpty() || seen.contains(entry.page) ||
        std::ranges::contains(kGone, line->title.value_or(""))) {
      continue;
    }
    seen.insert(entry.page);
    list.entries.append(entry);
  }
  return list;
}

}  // namespace owl::connection::link
