// SPDX-License-Identifier: BSD-3-Clause

#include <QTest>

#include "ytdlpattempts.h"

using owl::connection::web::ytdlp::Attempt;

class TestYtdlpAttempts : public QObject {
  Q_OBJECT

 private slots:
  // YouTube's links first skip its player's JS challenge (8.5 s against 45 s
  // for a link on the phone, 2026-11-14), then solve it.
  void youtubeSkipsTheChallengeFirst() {
    for (const char* link : {"https://www.youtube.com/watch?v=wTP2RUD_cL0",
                             "https://youtu.be/OnkTUKtxRic?si=9zXjpbFwADD5wlCZ",
                             "https://music.youtube.com/watch?v=l-5aPNxv-pU",
                             "https://m.youtube.com/watch?v=jNQXAC9IVRw"}) {
      const QList<Attempt> attempts =
          owl::connection::web::ytdlp::attemptsFor(QUrl(link));
      QCOMPARE(attempts.size(), 2);
      QCOMPARE(attempts[0].options,
               QStringList({QStringLiteral("--extractor-args"),
                            QStringLiteral("youtube:player_skip=js")}));
      QVERIFY(!attempts[0].solves_challenge);
      QVERIFY(attempts[1].options.isEmpty());
      QVERIFY(attempts[1].solves_challenge);
    }
  }

  void otherSitesOnce() {
    const QList<Attempt> attempts = owl::connection::web::ytdlp::attemptsFor(
        QUrl(QStringLiteral("https://vimeo.com/76979871")));
    QCOMPARE(attempts.size(), 1);
    QVERIFY(attempts[0].options.isEmpty());
    // rule34's and rule34video's are direct links: no JS challenge there.
    for (const char* link :
         {"https://api-cdn-mp4.rule34.xxx/images/1234/abcd.mp4?5678",
          "https://rule34video.com/get_file/58/x/3127000/3127200/"
          "3127200_1080p.mp4/?download=true"}) {
      const QList<Attempt> direct =
          owl::connection::web::ytdlp::attemptsFor(QUrl(link));
      QCOMPARE(direct.size(), 1);
      QVERIFY(direct[0].options.isEmpty());
    }
    // Not a host whose name merely ends like YouTube's.
    QCOMPARE(owl::connection::web::ytdlp::attemptsFor(
                 QUrl(QStringLiteral("https://notyoutube.com/x")))
                 .size(),
             1);
  }

  // What yt-dlp says when the formats it found without the challenge don't
  // work: the 403 of the screenshots, or no format left.
  void retriesWhatTheChallengeCanFix() {
    QVERIFY(owl::connection::web::ytdlp::worthRetrying(
        QStringLiteral("unable to download video data: HTTP Error 403: "
                       "Forbidden")));
    QVERIFY(owl::connection::web::ytdlp::worthRetrying(QStringLiteral(
        "[youtube] wTP2RUD_cL0: Requested format is not available. Use "
        "--list-formats for a list of available formats")));
    QVERIFY(owl::connection::web::ytdlp::worthRetrying(
        QStringLiteral("[youtube] x: No video formats found!")));
    QVERIFY(!owl::connection::web::ytdlp::worthRetrying(
        QStringLiteral("Unsupported URL: x")));
    QVERIFY(!owl::connection::web::ytdlp::worthRetrying(QString()));
  }

  // The player opens one URL: a file with video and audio. Without the
  // challenge YouTube offered a music video only as audio (format 251), so a
  // video page asks for video and gets the next attempt instead; a song of
  // YouTube Music may play as audio. When two files will do, YouTube's HD
  // comes before all that, and no other site's.
  void playerFormats() {
    using owl::connection::web::ytdlp::attemptsFor;
    using owl::connection::web::ytdlp::playerFormat;
    const QUrl video(QStringLiteral("https://youtu.be/wTP2RUD_cL0"));
    const QUrl song(QStringLiteral("https://music.youtube.com/watch?v=x"));
    const QUrl other(QStringLiteral("https://vimeo.com/76979871"));
    const QList<Attempt> attempts = attemptsFor(video);
    QCOMPARE(playerFormat(video, attempts[0]), QStringLiteral("b"));
    QCOMPARE(playerFormat(video, attempts[1]), QStringLiteral("b/ba"));
    QCOMPARE(playerFormat(song, attemptsFor(song)[0]), QStringLiteral("b/ba"));
    QCOMPARE(playerFormat(other, attemptsFor(other)[0]),
             QStringLiteral("b/ba"));

    const QString hd = playerFormat(video, attempts[0], true);
    QVERIFY(hd.startsWith(QStringLiteral("bv[vcodec^=avc1]")));
    QVERIFY(hd.contains(QStringLiteral("+ba[acodec^=mp4a]")));
    QVERIFY(hd.endsWith(QStringLiteral("/b")));
    QVERIFY(playerFormat(song, attemptsFor(song)[0], true)
                .endsWith(QStringLiteral("/b/ba")));
    QCOMPARE(playerFormat(other, attemptsFor(other)[0], true),
             QStringLiteral("b/ba"));
  }

  // The sound alone gets its cover and tags; of YouTube Music, the square in
  // the middle of the picture, which is the album's.
  void aSongsCover() {
    using owl::connection::web::ytdlp::songOptions;
    const QStringList song = songOptions(
        QUrl(QStringLiteral("https://music.youtube.com/watch?v=x")));
    QVERIFY(song.contains(QStringLiteral("--embed-thumbnail")));
    QVERIFY(song.contains(QStringLiteral("--embed-metadata")));
    QVERIFY(song.last().endsWith(
        QStringLiteral("crop=min(iw\\\\,ih):min(iw\\\\,ih)")));
    const QStringList other =
        songOptions(QUrl(QStringLiteral("https://soundcloud.com/a/b")));
    QVERIFY(other.contains(QStringLiteral("--embed-thumbnail")));
    QVERIFY(!other.contains(QStringLiteral("--postprocessor-args")));
  }

  // rule34video's CDN answers at remote_control.php: without the link's own
  // name, yt-dlp saved a video as "remote_control [remote_control].php".
  void aDirectFileKeepsItsName() {
    QCOMPARE(owl::connection::web::ytdlp::outputTemplate(QUrl(QStringLiteral(
                 "https://rule34video.com/get_file/58/x/3127000/3127200/"
                 "3127200_1080p.mp4/?download=true&download_filename=goddess-"
                 "i-hmv-pmv-eolora_1080p.mp4"))),
             QStringLiteral("goddess-i-hmv-pmv-eolora_1080p.mp4"));
    // A template: % doubled; and no character Android's storage refuses.
    QCOMPARE(owl::connection::web::ytdlp::outputTemplate(QUrl(QStringLiteral(
                 "https://x.test/f?filename=50%25%20off%3A%20a%3Fb.mp4"))),
             QStringLiteral("50%% off_ a_b.mp4"));
  }

  void aPageIsNamedByItsTitle() {
    for (const char* link : {"https://www.youtube.com/watch?v=wTP2RUD_cL0",
                             "https://x.test/", "https://x.test/post/123"}) {
      QCOMPARE(owl::connection::web::ytdlp::outputTemplate(QUrl(link)),
               QStringLiteral("%(title).150B [%(id)s].%(ext)s"));
    }
  }

  // yt-dlp refused rule34video's file as "php" (the redirect's target)
  // although it saves under the link's .mp4 name: the check is let off for a
  // direct file only.
  void aDirectFileIsLetOffTheExtensionCheck() {
    QCOMPARE(owl::connection::web::ytdlp::directFileOptions(QUrl(QStringLiteral(
                 "https://rule34video.com/get_file/58/x/4533000/4533845/"
                 "4533845_1080p.mp4/?download=true&download_filename=protocol-"
                 "heat_1080p.mp4"))),
             QStringList({QStringLiteral("--compat-options"),
                          QStringLiteral("allow-unsafe-ext")}));
    for (const char* link : {"https://www.youtube.com/watch?v=wTP2RUD_cL0",
                             "https://x.test/post/123"}) {
      QVERIFY(
          owl::connection::web::ytdlp::directFileOptions(QUrl(link)).isEmpty());
    }
  }
};

QTEST_MAIN(TestYtdlpAttempts)
#include "tst_ytdlpattempts.moc"
