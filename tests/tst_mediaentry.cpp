// SPDX-License-Identifier: BSD-3-Clause

#include <QString>
#include <QTest>
#include <QUrl>

#include "mediaentry.h"

class TestMediaEntry : public QObject {
  Q_OBJECT

 private slots:
  void nameOfDecodesContentIds() {
    QCOMPARE(sources::nameOf(QUrl(QStringLiteral(
                 "content://x/document/primary%3AMovies%2Fclip.mp4"))),
             QStringLiteral("clip.mp4"));
  }

  // A link's name is the file it names (linkFileName): rule34video's path
  // ends in "/", and the whole URL showed as its name; that name also tells
  // LinkResolver it is a file to play, not a page for yt-dlp.
  void aLinksNameIsItsFile() {
    QCOMPARE(sources::nameOf(QUrl(QStringLiteral(
                 "https://rule34video.com/get_file/58/x/3127000/3127200/"
                 "3127200_1080p.mp4/?download=true&download_filename=goddess-"
                 "i-hmv-pmv-eolora_1080p.mp4"))),
             QStringLiteral("goddess-i-hmv-pmv-eolora_1080p.mp4"));
    // Without one, the whole URL, as before.
    QCOMPARE(sources::nameOf(QUrl(QStringLiteral("https://x.test/"))),
             QStringLiteral("https://x.test/"));
    // A page's last segment names no file: YouTube's link showed as
    // "watch" (2026-11-16).
    QCOMPARE(sources::nameOf(QUrl(QStringLiteral(
                 "https://music.youtube.com/watch?v=WLX5wJ-Vxx0"))),
             QStringLiteral("https://music.youtube.com/watch?v=WLX5wJ-Vxx0"));
    QCOMPARE(sources::nameOf(QUrl::fromLocalFile("/m/a b.mp4")),
             QStringLiteral("a b.mp4"));
  }

  // "Movies" must not match "Movies2/clip.mp4".
  void isAtIsNotAPrefixMatch() {
    QVERIFY(
        sources::isAt(QUrl::fromLocalFile(QStringLiteral("/m/Movies/a.mp4")),
                      QStringLiteral("/m/Movies")));
    QVERIFY(
        !sources::isAt(QUrl::fromLocalFile(QStringLiteral("/m/Movies2/a.mp4")),
                       QStringLiteral("/m/Movies")));
  }

  void linksAreNeitherFilesNorContent() {
    QVERIFY(sources::isLink(QUrl(QStringLiteral("https://x.test/v.mp4?id=1"))));
    QVERIFY(sources::isLink(QUrl(QStringLiteral("rtsp://cam/1"))));
    QVERIFY(!sources::isLink(QUrl::fromLocalFile(QStringLiteral("/m/a.mp4"))));
    QVERIFY(!sources::isLink(QUrl(QStringLiteral("content://x/document/1"))));
    QVERIFY(!sources::isLink(QUrl()));
  }

  void keyOfIsTheEncodedUrl() {
    const QUrl link(QStringLiteral("https://x.test/v.mp4?id=1&t=2"));
    QCOMPARE(sources::keyOf(link), link.toString(QUrl::FullyEncoded));
  }

  // A link wears the design's "mp4" badge (README §15).
  void aLinkWearsMp4AndAudioIsNoMovie() {
    QCOMPARE(sources::entryFor(
                 QUrl(QStringLiteral("https://www.youtube.com/watch?v=x")))
                 .ext,
             QStringLiteral("mp4"));
    QVERIFY(
        !sources::entryFor(QUrl::fromLocalFile(QStringLiteral("/m/song.flac")))
             .movie);
    QCOMPARE(
        sources::entryFor(QUrl::fromLocalFile(QStringLiteral("/m/Clip.MKV")))
            .ext,
        QStringLiteral("mkv"));
  }
};

QTEST_MAIN(TestMediaEntry)
#include "tst_mediaentry.moc"
