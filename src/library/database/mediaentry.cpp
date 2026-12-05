// SPDX-License-Identifier: BSD-3-Clause

#include "mediaentry.h"

#include <QFileInfo>
#include <QLatin1StringView>

#include "linkname.h"
#include "thumbservice.h"

namespace owl::library::database::sources {

QString nameOf(const QUrl& source) {
  // A web link's is the media file it names (linkFileName: a query's
  // download_filename, or a path that ends in "/"); a page's last segment
  // ("watch" on YouTube) names none, and its whole URL stands until yt-dlp
  // gives its title.
  if (!source.isLocalFile() && source.scheme() != QLatin1String("content")) {
    const QString name = owl::connection::link::linkFileName(source);
    return owl::media::formats::mediaKindOf(name) ==
                   owl::media::formats::MediaKind::kNone
               ? source.toString()
               : name;
  }
  // A content:// URI ends in an encoded document id, such as
  // "primary%3AMovies%2Fclip.mp4": decoded, its last segment is the name.
  const QString path =
      QUrl::fromPercentEncoding(source.path(QUrl::FullyEncoded).toUtf8());
  const QString name = QFileInfo(path).fileName();
  return name.isEmpty() ? source.toString() : name;
}

bool isAt(const QUrl& source, const QString& path) {
  if (!source.isLocalFile() || path.isEmpty()) return false;
  const QString file = source.toLocalFile();
  // "Movies" must not match "Movies2/clip.mp4".
  return file == path || file.startsWith(path + QLatin1Char('/'));
}

bool isLink(const QUrl& source) {
  const QString scheme = source.scheme();
  return !scheme.isEmpty() && scheme != QLatin1StringView("file") &&
         scheme != QLatin1StringView("content");
}

QString keyOf(const QUrl& source) {
  return source.toString(QUrl::FullyEncoded);
}

Entry entryFor(const QUrl& source, qint64 duration_ms, const QString& title,
               double aspect) {
  const QString name = nameOf(source);
  const owl::media::formats::MediaKind kind =
      owl::media::formats::mediaKindOf(name);
  Entry entry{.source = source,
              .name = name,
              .kind = kind,
              // A link wears the design's "mp4" badge (README §15): what
              // yt-dlp hands the player is an MP4 file.
              .ext = kind == owl::media::formats::MediaKind::kNone
                         ? QStringLiteral("mp4")
                         : QFileInfo(name).suffix().toLower(),
              .movie = kind != owl::media::formats::MediaKind::kAudio,
              .duration_ms = duration_ms,
              .title = title,
              .aspect = aspect};
  // What the page table knows already; the rest is learnt in the
  // background (learnFacts).
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    const owl::media::thumbs::ThumbService::Facts facts = thumbs->facts(source);
    if (entry.aspect <= 0) entry.aspect = facts.aspect;
    if (entry.duration_ms < 0) entry.duration_ms = facts.duration_ms;
    if (entry.aspect <= 0 || entry.duration_ms < 0) thumbs->want({source});
  }
  return entry;
}

bool learnFacts(Entry& entry) {
  owl::media::thumbs::ThumbService* thumbs =
      owl::media::thumbs::ThumbService::instance();
  if (!thumbs) return false;
  const owl::media::thumbs::ThumbService::Facts facts =
      thumbs->facts(entry.source);
  const double aspect = facts.aspect > 0 ? facts.aspect : entry.aspect;
  const qint64 duration = facts.duration_ms >= 0 && entry.duration_ms < 0
                              ? facts.duration_ms
                              : entry.duration_ms;
  if (aspect == entry.aspect && duration == entry.duration_ms) return false;
  entry.aspect = aspect;
  entry.duration_ms = duration;
  return true;
}

}  // namespace owl::library::database::sources
