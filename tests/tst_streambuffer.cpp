// SPDX-License-Identifier: BSD-3-Clause

#include <QAudioOutput>
#include <QByteArray>
#include <QElapsedTimer>
#include <QFile>
#include <QMediaPlayer>
#include <QSignalSpy>
#include <QTest>
#include <QUrl>
#include <QVideoSink>
#include <algorithm>

#include "httpstub.h"
#include "streambuffer.h"

using owl::media::playback::StreamBuffer;

namespace {

constexpr int kTimeoutMs = 30000;

// 12 s of video, a keyframe a second, the index at the end of the file.
QByteArray video() {
  QFile file(QStringLiteral(TESTS_DATA_DIR "/media/long.mp4"));
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// Slow pieces: the whole of body in about ms.
HttpStub::Options inMs(const QByteArray& body, int ms) {
  const int pieces = static_cast<int>(body.size() / 8192) + 1;
  return {.chunk_ms = std::max(1, ms / pieces)};
}

// A real player (Qt's FFmpeg), its frames going nowhere.
struct Scene {
  HttpStub server;
  QMediaPlayer player;
  QVideoSink sink;
  StreamBuffer buffer;

  Scene() { player.setVideoSink(&sink); }

  QUrl serve(const QByteArray& body, const HttpStub::Options& options) {
    server.serve(QStringLiteral("/a.mp4"), body, options);
    return server.url(QStringLiteral("/a.mp4"));
  }
};

}  // namespace

// A video from the web on a real player, through the file it is brought to.
class TestStreamBuffer : public QObject {
  Q_OBJECT

 private slots:
  void init() { QVERIFY(!video().isEmpty()); }

  void takesAVideosLink() {
    QVERIFY(StreamBuffer::takes(QUrl(QStringLiteral("https://x/a.mp4?t=1"))));
    QVERIFY(StreamBuffer::takes(QUrl(QStringLiteral("http://x/get.php?f=1"))));
    QVERIFY(!StreamBuffer::takes(QUrl(QStringLiteral("https://x/a.m3u8?t"))));
    QVERIFY(!StreamBuffer::takes(QUrl(QStringLiteral("https://x/a.MPD"))));
    QVERIFY(!StreamBuffer::takes(QUrl(QStringLiteral("file:///a.mp4"))));
    QVERIFY(!StreamBuffer::takes(QUrl(QStringLiteral("rtsp://x/a"))));
    QVERIFY(!StreamBuffer::takes(QUrl()));
  }

  // It loads, says how long it is, plays to its end; the source is the link.
  void playsToTheEnd() {
    Scene scene;
    const QUrl url = scene.serve(video(), {});
    scene.buffer.open(&scene.player, url);
    QCOMPARE(scene.player.source(), url);
    QVERIFY(scene.buffer.on());
    scene.player.setPlaybackRate(4);
    scene.player.play();
    QTRY_COMPARE_WITH_TIMEOUT(scene.player.mediaStatus(),
                              QMediaPlayer::EndOfMedia, kTimeoutMs);
    QVERIFY(scene.player.duration() > 0);
    QCOMPARE(scene.player.error(), QMediaPlayer::NoError);
    QCOMPARE(scene.buffer.reach(), 1.0);
    QVERIFY(!scene.buffer.waiting());
  }

  // Its picture and its sound two files, as YouTube gives HD: a real player
  // takes them for one, both tracks there, seeks in it and plays to the end.
  void aPairPlaysAsOneVideo() {
    Scene scene;
    const auto media = [](const char* name) {
      QFile file(QStringLiteral(TESTS_DATA_DIR "/media/") +
                 QLatin1String(name));
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    scene.server.serve(QStringLiteral("/v"), media("pair_video.mp4"));
    scene.server.serve(QStringLiteral("/a"), media("pair_audio.mp4"));
    const QUrl url = scene.server.url(QStringLiteral("/v"));
    scene.buffer.open(&scene.player, url,
                      scene.server.url(QStringLiteral("/a")));
    scene.player.play();
    QTRY_COMPARE_WITH_TIMEOUT(scene.player.playbackState(),
                              QMediaPlayer::PlayingState, kTimeoutMs);
    QCOMPARE(scene.player.source(), url);
    QVERIFY(scene.player.hasVideo());
    QVERIFY(scene.player.hasAudio());
    QVERIFY(qAbs(scene.player.duration() - 12000) < 300);
    // The seek bar's frames need the picture's file only.
    QVERIFY(scene.buffer.fetch() != nullptr);
    QCOMPARE(scene.buffer.fetch()->url(), url);
    scene.player.setPosition(9500);
    QTRY_VERIFY_WITH_TIMEOUT(scene.player.position() >= 9500, kTimeoutMs);
    QVERIFY(scene.player.position() < 11500);
    QTRY_COMPARE_WITH_TIMEOUT(scene.player.mediaStatus(),
                              QMediaPlayer::EndOfMedia, kTimeoutMs);
    QCOMPARE(scene.player.error(), QMediaPlayer::NoError);
    QCOMPARE(scene.buffer.reach(), 1.0);
  }

  // Two files that don't go together: said, and nothing hangs.
  void aPairThatDoesNotFitIsRefused() {
    Scene scene;
    scene.server.serve(QStringLiteral("/v"), video());
    scene.server.serve(QStringLiteral("/a"), video());
    scene.buffer.open(&scene.player, scene.server.url(QStringLiteral("/v")),
                      scene.server.url(QStringLiteral("/a")));
    QTRY_VERIFY_WITH_TIMEOUT(scene.buffer.refused(), kTimeoutMs);
    QTRY_COMPARE_WITH_TIMEOUT(scene.player.mediaStatus(),
                              QMediaPlayer::InvalidMedia, kTimeoutMs);
  }

  // It comes slower than it plays: one wait, said on screen, and then it
  // plays to its end without another.
  void aSlowNetworkWaitsOnce() {
    Scene scene;
    const QByteArray body = video();
    // The whole of it in about 10 s, and it plays in 6.
    const QUrl url = scene.serve(body, inMs(body, 10'000));
    scene.player.setPlaybackRate(2);
    int waits = 0;
    bool was = false;
    QString said;
    connect(&scene.buffer, &StreamBuffer::changed, &scene.buffer, [&] {
      if (scene.buffer.waiting() && !was) ++waits;
      was = scene.buffer.waiting();
      if (was && scene.buffer.status().contains(QLatin1Char('%'))) {
        said = scene.buffer.status();
      }
    });
    scene.buffer.open(&scene.player, url);
    scene.player.play();
    QTRY_VERIFY_WITH_TIMEOUT(scene.buffer.waiting(), kTimeoutMs);
    QTRY_COMPARE(scene.player.playbackState(), QMediaPlayer::PausedState);
    QTRY_COMPARE_WITH_TIMEOUT(scene.player.mediaStatus(),
                              QMediaPlayer::EndOfMedia, kTimeoutMs);
    QCOMPARE(waits, 1);
    QVERIFY(said.startsWith(QStringLiteral("Buffering… ")));
    QCOMPARE(scene.buffer.status(), QString());
  }

  // Paused by the user meanwhile: it stays so, and goes on coming.
  void aPauseWhileItWaits() {
    Scene scene;
    const QByteArray body = video();
    const QUrl url = scene.serve(body, inMs(body, 4000));
    scene.buffer.open(&scene.player, url);
    scene.player.play();
    QTRY_VERIFY_WITH_TIMEOUT(scene.buffer.waiting(), kTimeoutMs);
    scene.buffer.stopWaiting();
    QVERIFY(!scene.buffer.waiting());
    QCOMPARE(scene.buffer.status(), QString());
    QTRY_COMPARE_WITH_TIMEOUT(scene.buffer.reach(), 1.0, kTimeoutMs);
    QCOMPARE(scene.player.playbackState(), QMediaPlayer::PausedState);
  }

  // Another video in the middle of a wait for the first: nothing hangs.
  void anotherVideoAtOnce() {
    Scene scene;
    const QUrl slow = scene.serve(video(), {.chunk_ms = 2000});
    scene.buffer.open(&scene.player, slow);
    scene.player.play();
    QTest::qWait(500);
    QElapsedTimer clock;
    clock.start();
    scene.server.serve(QStringLiteral("/b.mp4"), video());
    const QUrl other = scene.server.url(QStringLiteral("/b.mp4"));
    scene.buffer.open(&scene.player, other);
    QVERIFY2(clock.elapsed() < 1000,
             qPrintable(QString::number(clock.elapsed())));
    scene.player.setPlaybackRate(4);
    scene.player.play();
    QTRY_COMPARE_WITH_TIMEOUT(scene.player.mediaStatus(),
                              QMediaPlayer::EndOfMedia, kTimeoutMs);
    // And a file, then nothing.
    scene.buffer.set(&scene.player, QUrl::fromLocalFile(QStringLiteral(
                                        TESTS_DATA_DIR "/media/h264_sdr.mp4")));
    QVERIFY(!scene.buffer.on());
    QTRY_COMPARE_WITH_TIMEOUT(scene.player.mediaStatus(),
                              QMediaPlayer::LoadedMedia, kTimeoutMs);
    scene.buffer.set(&scene.player, QUrl());
    QCOMPARE(scene.player.mediaStatus(), QMediaPlayer::NoMedia);
  }

  // Let go of for the player's rest, then back: nothing is asked for again.
  void keptThroughARest() {
    Scene scene;
    const QUrl url = scene.serve(video(), {});
    scene.buffer.open(&scene.player, url);
    QTRY_COMPARE_WITH_TIMEOUT(scene.buffer.reach(), 1.0, kTimeoutMs);
    const qsizetype asked = scene.server.requests().size();
    scene.buffer.set(&scene.player, QUrl(), true);
    scene.buffer.open(&scene.player, url);
    QTRY_COMPARE_WITH_TIMEOUT(scene.player.mediaStatus(),
                              QMediaPlayer::LoadedMedia, kTimeoutMs);
    QCOMPARE(scene.server.requests().size(), asked);
  }

  // Not a video, says its server: the player says it couldn't, and the
  // session gives it the link itself, which FFmpeg may know better.
  void saysWhenItIsRefused() {
    Scene scene;
    const QUrl url = scene.serve(video(), {.type = "text/html"});
    const QSignalSpy failed(&scene.player, &QMediaPlayer::errorOccurred);
    scene.buffer.open(&scene.player, url);
    QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 1, kTimeoutMs);
    QVERIFY(scene.buffer.refused());
    scene.buffer.set(&scene.player, url);
    QVERIFY(!scene.buffer.refused());
    scene.player.setPlaybackRate(4);
    scene.player.play();
    QTRY_COMPARE_WITH_TIMEOUT(scene.player.mediaStatus(),
                              QMediaPlayer::EndOfMedia, kTimeoutMs);
  }
};

QTEST_MAIN(TestStreamBuffer)
#include "tst_streambuffer.moc"
