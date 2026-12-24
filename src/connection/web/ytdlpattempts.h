// SPDX-License-Identifier: BSD-3-Clause

#ifndef YTDLPATTEMPTS_H
#define YTDLPATTEMPTS_H

#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

/**
 * @file
 * The order yt-dlp is tried in for a link (LinkResolver, DownloadManager).
 * YouTube's links first skip its player's JavaScript challenge: QuickJS
 * solving it took 31 of the 45 s a link took on the phone (2026-11-14), and
 * without it a 1080p music video resolved in 8.5 s and downloaded whole at
 * 4-8 MiB/s. YouTube can change that at any time, so what looks like its
 * doing (a 403, no format left) gets one more attempt, with the challenge
 * solved.
 */
namespace owl::connection::web::ytdlp {

struct Attempt {
  QStringList options;   /**< Before the caller's own. */
  bool solves_challenge; /**< Whether YouTube's JS challenge gets solved. */
};

/**
 * youtube.com and its subdomains (www, m, music) and youtu.be; not a host
 * whose name only ends the same way (notyoutube.com).
 */
bool isYoutube(const QUrl& url);
/** A page of YouTube Music: a song, or a list of them. */
bool isYoutubeMusic(const QUrl& url);

/** The attempts for url, in order: one for a site other than YouTube. */
QList<Attempt> attemptsFor(const QUrl& url);

/**
 * Whether an attempt that failed with yt-dlp's words error is worth the next.
 */
bool worthRetrying(const QString& error);

/**
 * The format the player asks of url. Of YouTube, when apart says two files
 * will do, the picture and the sound of an HD video; else, and of any other
 * site, one file with both, or the best audio. Without the challenge YouTube
 * offered a music video only as audio (251), so there a video page asks for
 * video alone and gets the next attempt instead of playing as sound; a song
 * of YouTube Music may play as audio.
 */
QString playerFormat(const QUrl& url, const Attempt& attempt,
                     bool apart = false);

/**
 * yt-dlp's -o for a download of link. A link straight to a media file
 * (linkFileName() with a video, audio or picture extension) keeps that name:
 * yt-dlp follows a redirect and names the file after its target, and
 * rule34video's CDN answers at remote_control.php, so a video was saved as
 * "remote_control [remote_control].php" (2026-11-16). Anything else is
 * named by yt-dlp's title and id.
 */
QString outputTemplate(const QUrl& link);

/**
 * yt-dlp's options for a download of a direct file (outputTemplate() names
 * it): its "unusual extension" check let off, since yt-dlp takes the
 * extension from the redirect's target and refused rule34video's
 * remote_control.php (2026-11-16), though the file saves under the link's
 * own .mp4 name. Nothing for anything else, which keeps the check.
 */
QStringList directFileOptions(const QUrl& link);

/**
 * yt-dlp's options that put a song's cover, title, artist and album into the
 * file, by FFmpeg. YouTube's picture of a song is 16:9 with the album's cover
 * in the middle: of YouTube Music, only that square.
 */
QStringList songOptions(const QUrl& link);

}  // namespace owl::connection::web::ytdlp

#endif  // YTDLPATTEMPTS_H
