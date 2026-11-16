// SPDX-License-Identifier: BSD-3-Clause

#include <QString>
#include <QTest>
#include <QUrl>

#include "mediaentry.h"

class TestMediaEntry : public QObject {
  Q_OBJECT

 private slots:
  void nameOfDecodesContentIds() {
    QCOMPARE(media::nameOf(QUrl(QStringLiteral(
                 "content://x/document/primary%3AMovies%2Fclip.mp4"))),
             QStringLiteral("clip.mp4"));
  }

  // "Movies" must not match "Movies2/clip.mp4".
  void isAtIsNotAPrefixMatch() {
    QVERIFY(media::isAt(QUrl::fromLocalFile(QStringLiteral("/m/Movies/a.mp4")),
                        QStringLiteral("/m/Movies")));
    QVERIFY(
        !media::isAt(QUrl::fromLocalFile(QStringLiteral("/m/Movies2/a.mp4")),
                     QStringLiteral("/m/Movies")));
  }

  void linksAreNeitherFilesNorContent() {
    QVERIFY(media::isLink(QUrl(QStringLiteral("https://x.test/v.mp4?id=1"))));
    QVERIFY(media::isLink(QUrl(QStringLiteral("rtsp://cam/1"))));
    QVERIFY(!media::isLink(QUrl::fromLocalFile(QStringLiteral("/m/a.mp4"))));
    QVERIFY(!media::isLink(QUrl(QStringLiteral("content://x/document/1"))));
    QVERIFY(!media::isLink(QUrl()));
  }

  void keyOfIsTheEncodedUrl() {
    const QUrl link(QStringLiteral("https://x.test/v.mp4?id=1&t=2"));
    QCOMPARE(media::keyOf(link), link.toString(QUrl::FullyEncoded));
  }

  // A link wears the design's "mp4" badge (README §15).
  void aLinkWearsMp4AndAudioIsNoMovie() {
    QCOMPARE(media::entryFor(
                 QUrl(QStringLiteral("https://www.youtube.com/watch?v=x")))
                 .ext,
             QStringLiteral("mp4"));
    QVERIFY(
        !media::entryFor(QUrl::fromLocalFile(QStringLiteral("/m/song.flac")))
             .movie);
    QCOMPARE(
        media::entryFor(QUrl::fromLocalFile(QStringLiteral("/m/Clip.MKV"))).ext,
        QStringLiteral("mkv"));
  }
};

QTEST_MAIN(TestMediaEntry)
#include "tst_mediaentry.moc"
