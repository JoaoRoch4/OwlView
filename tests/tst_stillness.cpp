// SPDX-License-Identifier: BSD-3-Clause

#include <QTest>
#include <cstdint>
#include <optional>

#include "stillness.h"

using owl::media::formats::Stillness;

namespace {

/** 25 frames a second for seconds, a key frame every 2 s. */
struct Video {
  std::int64_t key = 40'000;
  std::int64_t between = 60;
  int seconds = 10;
};

/** Feeds it, up to where it says to stop; the frames taken. */
int feed(Stillness& stillness, const Video& video) {
  int taken = 0;
  for (; taken < video.seconds * 25; ++taken) {
    const bool key = taken % 50 == 0;
    if (!stillness.take(key ? video.key : video.between, key, taken * 40)) {
      break;
    }
  }
  return taken;
}

}  // namespace

// A video that is one picture, told by its packets' sizes (the user,
// 2026-12-24: "detectar quando o vídeo tem um frame só").
class TestStillness : public QObject {
  Q_OBJECT

 private slots:
  void nothingSaysNothing() {
    QCOMPARE(Stillness().still(), std::optional<bool>());
  }

  void aSingleFrame() {
    Stillness one;
    QVERIFY(one.take(90'000, true, 0));
    QCOMPARE(one.still(), std::optional(true));
  }

  // The same frame again and again.
  void aRepeatedFrame() {
    Stillness still;
    QCOMPARE(feed(still, {}), 250);
    QCOMPARE(still.still(), std::optional(true));
  }

  // The first key frame may weigh otherwise, and the encoder touches up the
  // picture right after one.
  void theEncodersStart() {
    Stillness still;
    QVERIFY(still.take(20'000, true, 0));
    for (int i = 1; i <= 12; ++i) QVERIFY(still.take(3'000, false, i * 40));
    for (int i = 13; i < 50; ++i) QVERIFY(still.take(60, false, i * 40));
    QVERIFY(still.take(40'000, true, 2'000));
    QVERIFY(still.take(40'100, true, 4'000));
    QVERIFY(still.take(39'900, true, 6'000));
    QCOMPARE(still.still(), std::optional(true));
  }

  // What moves is told within its first frames.
  void aVideoMoves() {
    Stillness moving;
    QCOMPARE(feed(moving, {.between = 2'000}), 13);
    QCOMPARE(moving.still(), std::optional(false));
  }

  // Slides: nothing between them, but each weighs its own.
  void slidesMove() {
    Stillness slides;
    QVERIFY(slides.take(40'000, true, 0));
    QVERIFY(slides.take(41'000, true, 10'000));
    QVERIFY(!slides.take(55'000, true, 20'000));
    QCOMPARE(slides.still(), std::optional(false));
  }

  // A line of a song's words over the picture.
  void wordsMove() {
    Stillness words;
    QVERIFY(words.take(40'000, true, 0));
    for (int i = 1; i < 50; ++i) QVERIFY(words.take(60, false, i * 40));
    QVERIFY(words.take(40'000, true, 2'000));
    for (int i = 51; i < 80; ++i) QVERIFY(words.take(60, false, i * 40));
    QVERIFY(!words.take(400, false, 3'200));
    QCOMPARE(words.still(), std::optional(false));
  }

  // Too short to be sure; long enough to stop looking.
  void howMuchIsLookedAt() {
    Stillness brief;
    feed(brief, {.seconds = 3});
    QCOMPARE(brief.still(), std::optional<bool>());
    QVERIFY(!brief.enough());
    Stillness lasting;
    feed(lasting, {.seconds = 61});
    QVERIFY(lasting.enough());
    QCOMPARE(lasting.still(), std::optional(true));
  }
};

QTEST_APPLESS_MAIN(TestStillness)
#include "tst_stillness.moc"
