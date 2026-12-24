// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QFile>
#include <QImage>
#include <QMediaPlayer>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QUrl>
#include <algorithm>
#include <cstdlib>

#include "httpstub.h"
#include "resourceaddresses.h"
#include "seekpreview.h"
#include "streambuffer.h"

using owl::media::playback::StreamBuffer;
using owl::media::thumbs::SeekPreview;
using owl::media::thumbs::SeekProvider;

namespace {

constexpr int kTimeoutMs = 15000;

// data/video/av1.mp4: red, green and blue, a second each.
QString colours() { return QStringLiteral(TESTS_DATA_DIR "/video/av1.mp4"); }

// What the bubble shows: the frame's picture, as QML asks for it.
QImage pictureOf(const SeekPreview& preview) {
  const QString id =
      preview.frame().toString().mid(QStringLiteral(OWL_SEEK_URL).size());
  SeekProvider provider;
  return provider.requestImage(id, nullptr, QSize());
}

bool looksLike(const QImage& image, const QColor& wanted) {
  if (image.isNull()) return false;
  const QColor shown = image.pixelColor(image.rect().center());
  return std::max({std::abs(shown.red() - wanted.red()),
                   std::abs(shown.green() - wanted.green()),
                   std::abs(shown.blue() - wanted.blue())}) < 24;
}

}  // namespace

// The frame under a finger that seeks: from memory, and of a video from the
// web too.
class TestSeekPreview : public QObject {
  Q_OBJECT

 private slots:
  void eachTimeHasItsFrame() {
    SeekPreview preview;
    preview.setSource(QUrl::fromLocalFile(colours()));
    QVERIFY(preview.frame().isEmpty());
    preview.request(200);
    QTRY_VERIFY_WITH_TIMEOUT(looksLike(pictureOf(preview), Qt::red),
                             kTimeoutMs);
    preview.request(1500);
    QTRY_VERIFY_WITH_TIMEOUT(looksLike(pictureOf(preview), Qt::green),
                             kTimeoutMs);
    preview.request(2900);
    QTRY_VERIFY_WITH_TIMEOUT(looksLike(pictureOf(preview), Qt::blue),
                             kTimeoutMs);
    // Back, from what was kept.
    preview.request(100);
    QTRY_VERIFY_WITH_TIMEOUT(looksLike(pictureOf(preview), Qt::red),
                             kTimeoutMs);
  }

  // Within the same key frame there is nothing new to show.
  void theSameFrameIsShownOnce() {
    SeekPreview preview;
    preview.setSource(QUrl::fromLocalFile(colours()));
    const QSignalSpy frames(&preview, &SeekPreview::frameChanged);
    preview.request(1100);
    QTRY_COMPARE_WITH_TIMEOUT(frames.count(), 1, kTimeoutMs);
    for (const qint64 ms : {1200, 1300, 1900}) {
      preview.request(ms);
      QTest::qWait(60);
    }
    QCOMPARE(frames.count(), 1);
  }

  void theDragsEndTakesItAway() {
    SeekPreview preview;
    preview.setSource(QUrl::fromLocalFile(colours()));
    preview.request(0);
    QTRY_VERIFY_WITH_TIMEOUT(!preview.frame().isEmpty(), kTimeoutMs);
    preview.clear();
    QVERIFY(preview.frame().isEmpty());
    // One asked for just before the end doesn't come after it.
    preview.request(1500);
    preview.clear();
    QTest::qWait(300);
    QVERIFY(preview.frame().isEmpty());
    // The next drag.
    preview.request(1500);
    QTRY_VERIFY_WITH_TIMEOUT(looksLike(pictureOf(preview), Qt::green),
                             kTimeoutMs);
  }

  void aSongHasNone() {
    SeekPreview preview;
    preview.setSource(QUrl(QStringLiteral("file:///music/song.mp3")));
    preview.request(1000);
    QTest::qWait(200);
    QVERIFY(preview.frame().isEmpty());
  }

  // A video from the web whose end hasn't come: the frame there is fetched
  // on the side, long before the video gets to it.
  void aVideoFromTheWeb() {
    QFile file(QStringLiteral(TESTS_DATA_DIR "/media/long.mp4"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray video = file.readAll();
    HttpStub server;
    // No name that says it is a video, and some 30 s to come whole.
    server.serve(QStringLiteral("/get"), video,
                 {.chunk_ms = 30'000 / static_cast<int>(video.size() / 8192)});
    const QUrl url = server.url(QStringLiteral("/get"));
    QMediaPlayer player;
    StreamBuffer stream;
    stream.open(&player, url);
    QTRY_COMPARE_WITH_TIMEOUT(player.mediaStatus(), QMediaPlayer::LoadedMedia,
                              30'000);
    // From now on it comes at once for who asks; the rest is under way.
    server.serve(QStringLiteral("/get"), video);
    SeekPreview preview;
    preview.setSource(player.source());
    preview.setStream(&stream);
    const auto fetch = stream.fetch();
    QVERIFY(fetch);
    const bool whole = fetch->look(0).whole;
    preview.request(8000);
    QTRY_VERIFY_WITH_TIMEOUT(!pictureOf(preview).isNull(), kTimeoutMs);
    QVERIFY(!whole);
    QCOMPARE(pictureOf(preview).size(), QSize(160, 90));
    stream.set(&player, QUrl());
  }

  // The video changes, or the player goes, with a frame under way.
  void anotherVideoMeanwhile() {
    for (int i = 0; i < 10; ++i) {
      SeekPreview preview;
      preview.setSource(QUrl::fromLocalFile(colours()));
      preview.request(i * 250);
      QTest::qWait(i * 3);
      preview.setSource(QUrl::fromLocalFile(
          QStringLiteral(TESTS_DATA_DIR "/media/long.mp4")));
      QVERIFY(preview.frame().isEmpty());
      preview.request(5000);
      QTest::qWait(i * 3);
    }
  }
};

QTEST_MAIN(TestSeekPreview)
#include "tst_seekpreview.moc"
