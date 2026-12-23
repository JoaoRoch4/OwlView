// SPDX-License-Identifier: BSD-3-Clause

#ifndef WEBADDRESSES_H
#define WEBADDRESSES_H

/**
 * @file
 * The web's hosts and links the app works with: the sites the manifest
 * opens, the boards and the app's XMP namespace. CMake reads them too
 * (addresses.h). The links the Credits only show are in creditlinks.h.
 */

/**
 * The app's own XMP namespace (TagFile), for what dc: has no field for. A
 * name, never fetched; the files already tagged carry it, so it stays.
 */
#define OWL_XMP_NAMESPACE "https://qtmediaplayer.local/ns/1.0/"
/**
 * YouTube's site, with its subdomains (yt-dlp's attempts; the manifest's
 * filter of YouTube links).
 */
#define OWL_YOUTUBE_HOST "youtube.com"
/** YouTube's short links. */
#define OWL_YOUTUBE_SHORT_HOST "youtu.be"
/** YouTube Music, which the manifest's filter names on its own. */
#define OWL_YOUTUBE_MUSIC_HOST "music." OWL_YOUTUBE_HOST
/**
 * The sites whose video pages the manifest offers to open (Android's "Open by
 * default"), each played through yt-dlp like a YouTube link (2026-12-15, the
 * user's request: "o app abre muito mais do que só o YouTube"). Only a
 * manifest placeholder: X (Twitter's new name).
 */
#define OWL_X_HOST "x.com"
/** Twitter's old host, still in shared links. */
#define OWL_TWITTER_HOST "twitter.com"
/** Instagram. */
#define OWL_INSTAGRAM_HOST "instagram.com"
/** TikTok. */
#define OWL_TIKTOK_HOST "tiktok.com"
/** Reddit. */
#define OWL_REDDIT_HOST "reddit.com"
/** Reddit's video host (`v.redd.it/<id>`). */
#define OWL_REDDIT_VIDEO_HOST "v.redd.it"
/** Vimeo. */
#define OWL_VIMEO_HOST "vimeo.com"
/** Dailymotion. */
#define OWL_DAILYMOTION_HOST "dailymotion.com"
/** Dailymotion's short links. */
#define OWL_DAILYMOTION_SHORT_HOST "dai.ly"
/** Twitch. */
#define OWL_TWITCH_HOST "twitch.tv"
/** Bilibili. */
#define OWL_BILIBILI_HOST "bilibili.com"
/** Bilibili's short links. */
#define OWL_BILIBILI_SHORT_HOST "b23.tv"
/**
 * The boards Image Board Helper names by site in a title such as
 * `rule34 <post>`: rule34's host.
 */
#define OWL_RULE34_HOST "rule34.xxx"
/** Gelbooru's host. */
#define OWL_GELBOORU_HOST "gelbooru.com"
/** Safebooru's host. */
#define OWL_SAFEBOORU_HOST "safebooru.org"
/** A board post's page (Gelbooru 0.2's): %1 is the host, %2 the post's id. */
#define OWL_BOARD_POST_URL "https://%1/index.php?page=post&s=view&id=%2"
/**
 * rule34's API (Gelbooru 0.2's `dapi`), which gives a post's tags with
 * their types (tagapi.h).
 */
#define OWL_RULE34_API_URL "https://api." OWL_RULE34_HOST "/index.php"

#endif  // WEBADDRESSES_H
