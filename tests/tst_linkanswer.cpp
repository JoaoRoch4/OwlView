// SPDX-License-Identifier: BSD-3-Clause

#include <QString>
#include <QTest>
#include <QUrl>

#include "linkanswer.h"

using owl::connection::link::isListPage;
using owl::connection::link::LinkList;
using owl::connection::link::readAnswer;
using owl::connection::link::readList;

namespace {

QUrl url(const char* text) { return QUrl(QString::fromLatin1(text)); }

}  // namespace

// What yt-dlp prints of a page, read: a stream, the two files of an HD
// video, or a list's pages.
class TestLinkAnswer : public QObject {
  Q_OBJECT

 private slots:
  void aList_data() {
    QTest::addColumn<QUrl>("page");
    QTest::addColumn<bool>("list");
    const auto row = [](const char* page, bool list) {
      QTest::newRow(page) << url(page) << list;
    };
    row("https://music.youtube.com/playlist?list=OLAK5uy_x&si=y", true);
    row("https://www.youtube.com/playlist?list=PLx", true);
    row("https://music.youtube.com/browse/MPREb_4pL8gzRtw1p", true);
    // One video, though opened from a list.
    row("https://music.youtube.com/watch?v=x&list=RDAMVMx", false);
    row("https://youtu.be/x?list=PLx", false);
    row("https://example.com/playlist?list=x", false);
    row("https://notyoutube.com/playlist", false);
  }

  void aList() {
    QFETCH(const QUrl, page);
    QTEST(isListPage(page), "list");
  }

  void oneFileWithBoth() {
    const auto answer = readAnswer(QStringLiteral(
        "{\"title\": \"A clip\", \"duration\": 61.5, \"url\": "
        "\"https://x.test/v?a=1&b=2\", \"thumbnail\": null, \"format_id\": "
        "\"18\", \"protocol\": \"https\", \"extractor\": \"youtube\", "
        "\"direct\": null, \"requested_formats\": null}\n"));
    QVERIFY(answer.has_value());
    QCOMPARE(answer->url, url("https://x.test/v?a=1&b=2"));
    QVERIFY(answer->audio.isEmpty());
    QCOMPARE(answer->title, QStringLiteral("A clip"));
    QCOMPARE(answer->duration_ms, 61500);
    QCOMPARE(answer->format, QStringLiteral("18"));
    QVERIFY(!answer->direct);
  }

  // HD: no url of its own, but two; whichever comes first, the picture is
  // the player's.
  void pictureAndSoundApart_data() {
    QTest::addColumn<QString>("formats");
    const QString picture = QStringLiteral(
        "{\"url\": \"https://x.test/v\", \"vcodec\": \"avc1.640028\", "
        "\"protocol\": \"https\", \"height\": 1080}");
    const QString sound = QStringLiteral(
        "{\"url\": \"https://x.test/a\", \"vcodec\": \"none\", "
        "\"acodec\": \"mp4a.40.2\"}");
    QTest::newRow("picture first") << picture + QLatin1Char(',') + sound;
    QTest::newRow("sound first") << sound + QLatin1Char(',') + picture;
  }

  void pictureAndSoundApart() {
    QFETCH(const QString, formats);
    const auto answer =
        readAnswer(QStringLiteral("{\"title\": \"HD\", \"format_id\": "
                                  "\"137+140\", \"requested_formats\": [%1]}")
                       .arg(formats));
    QVERIFY(answer.has_value());
    QCOMPARE(answer->url, url("https://x.test/v"));
    QCOMPARE(answer->audio, url("https://x.test/a"));
    QCOMPARE(answer->duration_ms, -1);
  }

  // A song has an album: its picture is the album's cover in the middle of a
  // 16:9 one, to be cut square. A video's stays whole; no artist, its channel.
  void aSongsCover() {
    const auto song = readAnswer(QStringLiteral(
        "{\"url\": \"https://x.test/a\", \"thumbnail\": "
        "\"https://i.test/c.webp\", \"album\": \"Revival\", \"artist\": "
        "\"Eminem\", \"channel\": \"EminemMusic\"}"));
    QVERIFY(song.has_value());
    QCOMPARE(song->thumbnail, url("https://i.test/c.webp#square"));
    QCOMPARE(song->artist, QStringLiteral("Eminem"));
    const auto video = readAnswer(QStringLiteral(
        "{\"url\": \"https://x.test/v\", \"thumbnail\": "
        "\"https://i.test/v.webp\", \"album\": null, \"channel\": \"C\"}"));
    QVERIFY(video.has_value());
    QCOMPARE(video->thumbnail, url("https://i.test/v.webp"));
    QCOMPARE(video->artist, QStringLiteral("C"));
  }

  // The list's own line, the last: an album's has its cover, the largest; a
  // playlist's is only its first video's picture.
  void anAlbumsCover_data() {
    QTest::addColumn<QString>("id");
    QTest::addColumn<QUrl>("cover");
    QTest::newRow("album") << QStringLiteral("OLAK5uy_x")
                           << url("https://i.test/1200.jpg");
    QTest::newRow("playlist") << QStringLiteral("PLx") << QUrl();
  }

  void anAlbumsCover() {
    QFETCH(const QString, id);
    const LinkList list =
        readList(QStringLiteral(
                     "{\"url\": \"https://music.youtube.com/watch?v=1\", "
                     "\"title\": \"One\"}\n"
                     "{\"id\": \"%1\", \"title\": \"Album - X\", "
                     "\"thumbnails\": [{\"url\": \"https://i.test/180.jpg\"}, "
                     "{\"url\": \"https://i.test/1200.jpg\"}]}\n")
                     .arg(id));
    QCOMPARE(list.entries.size(), 1);
    QCOMPARE(list.title, QStringLiteral("Album - X"));
    QTEST(list.cover, "cover");
  }

  void nothingToPlay() {
    QVERIFY(!readAnswer(QStringLiteral("{\"title\": \"x\"}")).has_value());
    QVERIFY(!readAnswer(QStringLiteral("ERROR: no")).has_value());
    QVERIFY(!readAnswer(QString()).has_value());
  }

  // A line a video, in their order; the ones that are gone, and one there
  // twice, left out; a line that is no answer doesn't matter.
  void aListsPages() {
    const LinkList list = readList(QStringLiteral(
        "WARNING: something\n"
        "{\"url\": \"https://music.youtube.com/watch?v=1\", \"title\": "
        "\"One\", \"duration\": 200, \"thumbnails\": [{\"url\": "
        "\"https://i.test/s.jpg\", \"height\": 94}, {\"url\": "
        "\"https://i.test/l.jpg\"}], \"playlist_title\": \"Album - X\"}\n"
        "{\"url\": \"https://music.youtube.com/watch?v=2\", \"title\": "
        "\"[Private video]\", \"duration\": null, \"thumbnails\": []}\n"
        "{\"url\": \"https://music.youtube.com/watch?v=3\", \"title\": "
        "\"Three\", \"duration\": null, \"thumbnails\": null}\n"
        "{\"url\": \"https://music.youtube.com/watch?v=1\", \"title\": "
        "\"One\"}\n"));
    QCOMPARE(list.title, QStringLiteral("Album - X"));
    QCOMPARE(list.entries.size(), 2);
    QCOMPARE(list.entries.at(0).page,
             url("https://music.youtube.com/watch?v=1"));
    QCOMPARE(list.entries.at(0).title, QStringLiteral("One"));
    QCOMPARE(list.entries.at(0).duration_ms, 200'000);
    QCOMPARE(list.entries.at(0).thumbnail, url("https://i.test/l.jpg"));
    QCOMPARE(list.entries.at(1).title, QStringLiteral("Three"));
    QCOMPARE(list.entries.at(1).duration_ms, -1);
    QVERIFY(list.entries.at(1).thumbnail.isEmpty());
  }
};

QTEST_GUILESS_MAIN(TestLinkAnswer)
#include "tst_linkanswer.moc"
