// SPDX-License-Identifier: BSD-3-Clause

#include <QTest>

#include "ytdlpattempts.h"

using ytdlp::Attempt;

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
      const QList<Attempt> attempts = ytdlp::attemptsFor(QUrl(link));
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
    const QList<Attempt> attempts =
        ytdlp::attemptsFor(QUrl(QStringLiteral("https://vimeo.com/76979871")));
    QCOMPARE(attempts.size(), 1);
    QVERIFY(attempts[0].options.isEmpty());
    // Not a host whose name merely ends like YouTube's.
    QCOMPARE(
        ytdlp::attemptsFor(QUrl(QStringLiteral("https://notyoutube.com/x")))
            .size(),
        1);
  }

  // What yt-dlp says when the formats it found without the challenge don't
  // work: the 403 of the screenshots, or no format left.
  void retriesWhatTheChallengeCanFix() {
    QVERIFY(ytdlp::worthRetrying(
        QStringLiteral("unable to download video data: HTTP Error 403: "
                       "Forbidden")));
    QVERIFY(ytdlp::worthRetrying(QStringLiteral(
        "[youtube] wTP2RUD_cL0: Requested format is not available. Use "
        "--list-formats for a list of available formats")));
    QVERIFY(ytdlp::worthRetrying(
        QStringLiteral("[youtube] x: No video formats found!")));
    QVERIFY(!ytdlp::worthRetrying(QStringLiteral("Unsupported URL: x")));
    QVERIFY(!ytdlp::worthRetrying(QString()));
  }

  // The player opens one URL: a file with video and audio. Without the
  // challenge YouTube offered a music video only as audio (format 251), so a
  // video page asks for video and gets the next attempt instead; a song of
  // YouTube Music may play as audio.
  void playerFormats() {
    const QUrl video(QStringLiteral("https://youtu.be/wTP2RUD_cL0"));
    const QUrl song(QStringLiteral("https://music.youtube.com/watch?v=x"));
    const QUrl other(QStringLiteral("https://vimeo.com/76979871"));
    const QList<Attempt> attempts = ytdlp::attemptsFor(video);
    QCOMPARE(ytdlp::playerFormat(video, attempts[0]), QStringLiteral("b"));
    QCOMPARE(ytdlp::playerFormat(video, attempts[1]), QStringLiteral("b/ba"));
    QCOMPARE(ytdlp::playerFormat(song, ytdlp::attemptsFor(song)[0]),
             QStringLiteral("b/ba"));
    QCOMPARE(ytdlp::playerFormat(other, ytdlp::attemptsFor(other)[0]),
             QStringLiteral("b/ba"));
  }
};

QTEST_MAIN(TestYtdlpAttempts)
#include "tst_ytdlpattempts.moc"
