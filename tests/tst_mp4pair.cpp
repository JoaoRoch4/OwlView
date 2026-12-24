// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QFile>
#include <QTest>
#include <QThread>
#include <atomic>
#include <memory>
#include <optional>

#include "httpstub.h"
#include "mp4pair.h"
#include "streampair.h"

using owl::connection::web::Mp4Pair;
using owl::connection::web::StreamPair;
using From = Mp4Pair::From;

namespace {

/** The two files of a video on YouTube, as ffmpeg makes them (data/media). */
QByteArray file(const char* name) {
  QFile found(QStringLiteral(TESTS_DATA_DIR "/media/") + QLatin1String(name));
  return found.open(QIODevice::ReadOnly) ? found.readAll() : QByteArray();
}
QByteArray picture() { return file("pair_video.mp4"); }
QByteArray sound() { return file("pair_audio.mp4"); }

std::optional<Mp4Pair> pairOf(const QByteArray& video,
                              const QByteArray& audio) {
  const auto video_head = Mp4Pair::headLength(video);
  const auto audio_head = Mp4Pair::headLength(audio);
  if (!video_head || !audio_head) return std::nullopt;
  return Mp4Pair::make(video.first(*video_head), video.size(),
                       audio.first(*audio_head), audio.size());
}

}  // namespace

// A video and its sound, two files, as one MP4 (YouTube in HD).
class TestMp4Pair : public QObject {
  Q_OBJECT

 private slots:
  void init() { QVERIFY(!picture().isEmpty() && !sound().isEmpty()); }

  // Asked with a little of the file, it says how much more it needs.
  void aHeadAsksForWhatItLacks() {
    const QByteArray video = picture();
    const auto all = Mp4Pair::headLength(video);
    QVERIFY(all.has_value());
    QByteArray start = video.first(16);
    int asked = 0;
    while (true) {
      const auto needed = Mp4Pair::headLength(start);
      QVERIFY(needed.has_value());
      if (*needed <= start.size()) break;
      QVERIFY(++asked < 20);
      start = video.first(*needed);
    }
    QCOMPARE(Mp4Pair::headLength(start), all);
  }

  void whatIsNoFragmentedMp4() {
    QVERIFY(!Mp4Pair::headLength(QByteArray(64, 'x')));
    QVERIFY(!Mp4Pair::headLength("<!doctype html><html><body>no</body>"));
    // An ordinary MP4: no list of pieces before its media.
    QVERIFY(!pairOf(file("h264_sdr.mp4"), sound()));
    // Cut short of its last pieces.
    const QByteArray video = picture();
    const auto head = Mp4Pair::headLength(video);
    const QByteArray audio = sound();
    QVERIFY(!Mp4Pair::make(video.first(*head), video.size() / 2,
                           audio.first(*Mp4Pair::headLength(audio)),
                           audio.size()));
  }

  // The pieces follow one another with no gap, each file's in its order, and
  // every place leads there and back.
  void thePiecesFillThePair() {
    const auto pair = pairOf(picture(), sound());
    QVERIFY(pair.has_value());
    qint64 at = 0;
    qint64 video = -1;
    qint64 audio = -1;
    int videos = 0;
    int audios = 0;
    for (const Mp4Pair::Piece& piece : pair->pieces()) {
      QCOMPARE(piece.at, at);
      at += piece.length;
      if (piece.from == From::kHead) continue;
      qint64& last = piece.from == From::kVideo ? video : audio;
      QVERIFY(piece.there > last);
      last = piece.there;
      ++(piece.from == From::kVideo ? videos : audios);
      const qint64 middle = piece.at + piece.length / 2;
      QCOMPARE(pair->pieceAt(middle).at, piece.at);
      QCOMPARE(pair->atOf(piece.from, pair->thereOf(middle, piece.from)),
               middle);
    }
    QCOMPARE(at, pair->size());
    QVERIFY(videos >= 3);
    QVERIFY(audios >= 2);
    QCOMPARE(pair->atOf(From::kVideo, picture().size()), pair->size());
    QCOMPARE(pair->atOf(From::kAudio, sound().size()), pair->size());
    // The head's first: nothing of either read yet.
    QCOMPARE(pair->thereOf(0, From::kVideo), pair->pieces()[1].there);
  }

  // Read through two servers in odd lengths, it is what putting the pieces
  // together says, only the sound's track numbers changed.
  void readsAsOneFile() {
    HttpStub server;
    server.serve(QStringLiteral("/v"), picture());
    server.serve(QStringLiteral("/a"), sound());
    const auto pair = pairOf(picture(), sound());
    QVERIFY(pair.has_value());
    QByteArray wanted = pair->head();
    for (const Mp4Pair::Piece& piece : pair->pieces()) {
      if (piece.from == From::kHead) continue;
      QByteArray bytes = (piece.from == From::kVideo ? picture() : sound())
                             .sliced(piece.there, piece.length);
      if (piece.from == From::kAudio) {
        const qint64 id = Mp4Pair::trackIdAt(bytes);
        QVERIFY(id > 0);
        QCOMPARE(bytes.sliced(id, 4), QByteArray("\0\0\0\1", 4));
        bytes.replace(id, 4, pair->audioId());
      }
      wanted += bytes;
    }
    QCOMPARE(wanted.size(), pair->size());

    StreamPair stream(server.url(QStringLiteral("/v")),
                      server.url(QStringLiteral("/a")));
    std::atomic<bool> gone = false;
    QByteArray got;
    bool ready = false;
    std::atomic<bool> done = false;
    // Off this thread, which is the server's.
    const std::unique_ptr<QThread> reader(QThread::create([&] {
      ready = stream.ready(gone);
      QByteArray some(977, Qt::Uninitialized);
      qint64 length = 0;
      while (ready && (length = stream.read(got.size(), some.data(),
                                            some.size(), gone)) > 0) {
        got.append(some.constData(), length);
      }
      done = true;
    }));
    reader->start();
    QTRY_VERIFY_WITH_TIMEOUT(done, 20000);
    reader->wait();
    QVERIFY(ready);
    QCOMPARE(got.size(), wanted.size());
    QVERIFY(got == wanted);
    const auto look = stream.look(0);
    QVERIFY(look.whole);
    QCOMPARE(look.size, wanted.size());
    QCOMPARE(look.ahead_to, wanted.size());
  }

  // Two that don't fit are refused, before anything is read.
  void refusesWhatDoesNotFit() {
    HttpStub server;
    server.serve(QStringLiteral("/v"), picture());
    server.serve(QStringLiteral("/a"), file("h264_sdr.mp4"));
    StreamPair stream(server.url(QStringLiteral("/v")),
                      server.url(QStringLiteral("/a")));
    std::atomic<bool> gone = false;
    std::atomic<int> ready = -1;
    const std::unique_ptr<QThread> reader(
        QThread::create([&] { ready = stream.ready(gone) ? 1 : 0; }));
    reader->start();
    QTRY_COMPARE_WITH_TIMEOUT(ready.load(), 0, 20000);
    reader->wait();
    QVERIFY(stream.look(0).refused);
  }
};

QTEST_GUILESS_MAIN(TestMp4Pair)
#include "tst_mp4pair.moc"
