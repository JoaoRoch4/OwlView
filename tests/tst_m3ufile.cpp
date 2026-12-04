// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QString>
#include <QTest>
#include <QUrl>

#include "m3ufile.h"

namespace owl::library::playlist::m3u {
// QCOMPARE's message on a mismatch (found by ADL).
char* toString(ParseError error) {
  return QTest::toString(static_cast<int>(error));
}
}  // namespace owl::library::playlist::m3u

class TestM3uFile : public QObject {
  Q_OBJECT

 private slots:
  // A local file with a space and a link with a query come back as they went.
  void roundTrip() {
    const owl::library::playlist::m3u::Playlist playlist{
        QStringLiteral("Filmes"),
        {{QUrl::fromLocalFile(
              QStringLiteral("/storage/emulated/0/Movies/a b.mp4")),
          QStringLiteral("A"), 125'000},
         {QUrl(QStringLiteral("https://x.test/v.mp4?id=1&t=2")),
          QStringLiteral("rule34 12345"), -1}}};
    const owl::library::playlist::m3u::Parsed back =
        owl::library::playlist::m3u::parse(
            owl::library::playlist::m3u::write(playlist),
            QUrl::fromLocalFile(QStringLiteral("/x/f.m3u8")));
    QCOMPARE(back.error, owl::library::playlist::m3u::ParseError::kNone);
    QCOMPARE(back.playlist.name, QStringLiteral("Filmes"));
    QCOMPARE(back.playlist.items.size(), 2);
    QCOMPARE(back.playlist.items[0].location, playlist.items[0].location);
    QCOMPARE(back.playlist.items[0].title, QStringLiteral("A"));
    QCOMPARE(back.playlist.items[0].duration_ms, qint64{125'000});
    QCOMPARE(back.playlist.items[1].location, playlist.items[1].location);
    QCOMPARE(back.playlist.items[1].title, QStringLiteral("rule34 12345"));
    QCOMPARE(back.playlist.items[1].duration_ms, qint64{-1});
  }

  // What write() puts out, line by line; an item without a title gets its
  // file's name.
  void writtenAsExtm3u() {
    const owl::library::playlist::m3u::Playlist playlist{
        QStringLiteral("Mix"),
        {{QUrl::fromLocalFile(QStringLiteral("/m/song.mp3")), QString(),
          61'400}}};
    QCOMPARE(owl::library::playlist::m3u::write(playlist),
             QByteArray("#EXTM3U\n#PLAYLIST:Mix\n#EXTINF:61,song.mp3\n"
                        "/m/song.mp3\n"));
  }

  void bomCrlfAndRelativePaths() {
    const QByteArray bytes(
        "\xEF\xBB\xBF#EXTM3U\r\n#EXTINF:10,X\r\n\r\nsub/c.mp4\r\n");
    const owl::library::playlist::m3u::Parsed read =
        owl::library::playlist::m3u::parse(
            bytes, QUrl::fromLocalFile(QStringLiteral("/m/list.m3u8")));
    QCOMPARE(read.error, owl::library::playlist::m3u::ParseError::kNone);
    QCOMPARE(read.playlist.items.size(), 1);
    QCOMPARE(read.playlist.items[0].location,
             QUrl::fromLocalFile(QStringLiteral("/m/sub/c.mp4")));
    QCOMPARE(read.playlist.items[0].title, QStringLiteral("X"));
    QCOMPARE(read.playlist.items[0].duration_ms, qint64{10'000});
    QCOMPARE(read.playlist.name, QStringLiteral("list"));
  }

  // Players write attributes before the comma (#EXTINF:-1 tvg-id="x",Name);
  // a plain .m3u has no #EXTINF at all.
  void attributesAndPlainLists() {
    const owl::library::playlist::m3u::Parsed read =
        owl::library::playlist::m3u::parse(
            "#EXTM3U\n#EXTINF:-1 tvg-id=\"a,b\",Name, with comma\n"
            "https://x.test/a.mp4\n/m/b.mp4\n",
            QUrl());
    QCOMPARE(read.playlist.items.size(), 2);
    QCOMPARE(read.playlist.items[0].duration_ms, qint64{-1});
    QCOMPARE(read.playlist.items[0].title, QStringLiteral("Name, with comma"));
    QCOMPARE(read.playlist.items[1].location,
             QUrl::fromLocalFile(QStringLiteral("/m/b.mp4")));
    QVERIFY(read.playlist.items[1].title.isEmpty());
  }

  void anHlsStreamIsRefused() {
    QCOMPARE(owl::library::playlist::m3u::parse(
                 "#EXTM3U\n#EXT-X-TARGETDURATION:6\nseg1.ts\n",
                 QUrl::fromLocalFile(QStringLiteral("/m/s.m3u8")))
                 .error,
             owl::library::playlist::m3u::ParseError::kStream);
  }

  void emptyIsSaid() {
    QCOMPARE(owl::library::playlist::m3u::parse("#EXTM3U\n", QUrl()).error,
             owl::library::playlist::m3u::ParseError::kEmpty);
    QCOMPARE(owl::library::playlist::m3u::parse(QByteArray(), QUrl()).error,
             owl::library::playlist::m3u::ParseError::kEmpty);
  }

  void relativeUnderContentIsDropped() {
    QCOMPARE(
        owl::library::playlist::m3u::parse(
            "#EXTM3U\nc.mp4\n", QUrl(QStringLiteral("content://p/document/1")))
            .error,
        owl::library::playlist::m3u::ParseError::kEmpty);
  }
};

QTEST_GUILESS_MAIN(TestM3uFile)
#include "tst_m3ufile.moc"
