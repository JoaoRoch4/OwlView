// SPDX-License-Identifier: BSD-3-Clause

#include "ytdlpattempts.h"

#include <QChar>
#include <QStringView>

#include "linkname.h"
#include "mediakind.h"
#include "webaddresses.h"

namespace owl::connection::web::ytdlp {

namespace {

bool onHost(const QString& host, QLatin1String domain) {
  return host == domain || (host.endsWith(domain) &&
                            host.at(host.size() - domain.size() - 1) == u'.');
}

}  // namespace

bool isYoutubeMusic(const QUrl& url) {
  return url.host().toLower() == QLatin1String(OWL_YOUTUBE_MUSIC_HOST);
}

bool isYoutube(const QUrl& url) {
  const QString host = url.host().toLower();
  return onHost(host, QLatin1String(OWL_YOUTUBE_HOST)) ||
         onHost(host, QLatin1String(OWL_YOUTUBE_SHORT_HOST));
}

QList<Attempt> attemptsFor(const QUrl& url) {
  if (!isYoutube(url)) return {Attempt{{}, true}};
  return {Attempt{{QStringLiteral("--extractor-args"),
                   QStringLiteral("youtube:player_skip=js")},
                  false},
          Attempt{{}, true}};
}

bool worthRetrying(const QString& error) {
  // yt-dlp's words when the formats it found without the challenge don't
  // work: their URLs refused (403), or none of them was the one asked for.
  for (const QLatin1String words :
       {QLatin1String("HTTP Error 403"),
        QLatin1String("Requested format is not available"),
        QLatin1String("No video formats found")}) {
    if (error.contains(words, Qt::CaseInsensitive)) return true;
  }
  return false;
}

QString playerFormat(const QUrl& url, const Attempt& attempt, bool apart) {
  const bool youtube = isYoutube(url);
  // YouTube gives anything past 360p as two files, the picture and the sound
  // (StreamPair): H.264 and AAC, which the phone decodes in hardware, up to
  // 1080p, upright ones too. The rest of the list is for when it has none.
  const QString hd =
      youtube && apart
          ? QStringLiteral(
                "bv[vcodec^=avc1][width<=1920][height<=1920][protocol=https]"
                "+ba[acodec^=mp4a][protocol=https]/")
          : QString();
  // A video page without the challenge may offer only its audio (251): asking
  // for a file with both makes yt-dlp fail ("Requested format is not
  // available"), and the next attempt solves the challenge, instead of the
  // video playing as sound.
  if (youtube && !isYoutubeMusic(url) && !attempt.solves_challenge) {
    return hd + QStringLiteral("b");
  }
  // The best single file with video and audio, else the best audio.
  return hd + QStringLiteral("b/ba");
}

namespace {

/** linkFileName() when it names a media file (a direct link), else empty. */
QString directFileName(const QUrl& link) {
  QString name = owl::connection::link::linkFileName(link);
  if (name.isEmpty() || owl::media::formats::mediaKindOf(name) ==
                            owl::media::formats::MediaKind::kNone) {
    return {};
  }
  return name;
}

}  // namespace

QString outputTemplate(const QUrl& link) {
  QString name = directFileName(link);
  if (name.isEmpty()) {
    return QStringLiteral("%(title).150B [%(id)s].%(ext)s");
  }
  // --windows-filenames sanitizes the template's fields, not its literal
  // text: Android's shared storage refuses these, and % starts a field.
  name = owl::connection::link::storageSafeName(name);
  return name.replace(u'%', QStringLiteral("%%"));
}

QStringList directFileOptions(const QUrl& link) {
  if (directFileName(link).isEmpty()) return {};
  return {QStringLiteral("--compat-options"),
          QStringLiteral("allow-unsafe-ext")};
}

QStringList songOptions(const QUrl& link) {
  QStringList options{
      QStringLiteral("--embed-metadata"), QStringLiteral("--embed-thumbnail"),
      QStringLiteral("--convert-thumbnails"), QStringLiteral("jpg")};
  if (isYoutubeMusic(link)) {
    // An unescaped comma would end the filter.
    options << QStringLiteral("--postprocessor-args")
            << QStringLiteral(
                   "ThumbnailsConvertor+ffmpeg_o:-vf crop=min(iw\\\\,ih):min("
                   "iw\\\\,ih)");
  }
  return options;
}

}  // namespace owl::connection::web::ytdlp
