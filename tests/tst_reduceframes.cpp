// SPDX-License-Identifier: BSD-3-Clause

#include <QTest>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "deinterlace.hpp"
#include "scale.hpp"
#include "scenecut.hpp"

using vreduce::Deinterlacer;
using vreduce::Frame;
using vreduce::Nv12Layout;
using vreduce::Scaler;
using vreduce::SceneCut;

namespace {

constexpr AVRational kTime = {1, 25};

/** The scene's luma at a moment: slanted bars that move, and a flat ground. */
double luma(double x, double y, double moment) {
  return 126 + 70 * std::sin(x * 30 + y * 11 - moment * 0.7);
}

/**
 * The scene as YUV 4:2:0, frame number's: whole, or with the odd lines from
 * half a frame later, as an interlaced camera films it.
 */
Frame film(int width, int height, double number, bool interlaced) {
  Frame frame = vreduce::make_frame();
  frame->width = width;
  frame->height = height;
  frame->format = AV_PIX_FMT_YUV420P;
  frame->color_range = AVCOL_RANGE_MPEG;
  frame->colorspace = AVCOL_SPC_BT709;
  frame->best_effort_timestamp = std::llround(number);
  frame->duration = 1;
  if (interlaced) {
    frame->flags |= AV_FRAME_FLAG_INTERLACED | AV_FRAME_FLAG_TOP_FIELD_FIRST;
  }
  if (av_frame_get_buffer(frame.get(), 0) < 0) return nullptr;
  for (int y = 0; y < height; ++y) {
    std::uint8_t* const row =
        frame->data[0] + static_cast<std::ptrdiff_t>(y) * frame->linesize[0];
    const double moment = 2 * number + (interlaced && y % 2 == 1 ? 1 : 0);
    for (int x = 0; x < width; ++x) {
      row[x] = static_cast<std::uint8_t>(
          std::lround(luma((x + 0.5) / width, (y + 0.5) / height, moment)));
    }
  }
  for (int plane = 1; plane < 3; ++plane) {
    for (int y = 0; y < height / 2; ++y) {
      std::fill_n(frame->data[plane] +
                      static_cast<std::ptrdiff_t>(y) * frame->linesize[plane],
                  width / 2, std::uint8_t{128});
    }
  }
  return frame;
}

/** How far a picture's rows are, on average, from the scene at moment. */
double distance(const std::uint8_t* rows, int stride, int width, int height,
                double moment) {
  double sum = 0;
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      sum += std::abs(rows[static_cast<std::ptrdiff_t>(y) * stride + x] -
                      luma((x + 0.5) / width, (y + 0.5) / height, moment));
    }
  }
  return sum / width / height;
}

double distance(const AVFrame& frame, double moment) {
  return distance(frame.data[0], frame.linesize[0], frame.width, frame.height,
                  moment);
}

}  // namespace

// The frames of a conversion to 1080p, between the decoder and the encoder.
class TestReduceFrames : public QObject {
  Q_OBJECT

 private slots:
  // The encoder's buffer gets the scene, the same from one thread as from
  // four, and nothing past the picture is written.
  void scaledByManyThreadsItIsTheSame() {
    const Frame source = film(1280, 720, 0, false);
    const Nv12Layout layout{704, 368};  // The encoder's: wider and taller.
    const std::size_t size = std::size_t{704} * 368 * 3 / 2;
    std::vector<std::uint8_t> one(size, 7);
    std::vector<std::uint8_t> four(size, 7);
    for (auto [threads, out] : {std::pair{1, &one}, std::pair{4, &four}}) {
      auto scaler =
          Scaler::open(1280, 720, AV_PIX_FMT_YUV420P, AVCOL_RANGE_MPEG,
                       AVCOL_SPC_BT709, 640, 360, threads);
      QVERIFY(scaler.has_value());
      QVERIFY(
          scaler->scale(*source, out->data(), out->size(), layout).has_value());
    }
    QCOMPARE(four, one);
    QVERIFY(distance(four.data(), layout.stride, 640, 360, 0) < 1);
    QCOMPARE(four[std::size_t{704} * 367], std::uint8_t{7});
    // The colour's plane, after slice_height rows: a grey scene.
    QCOMPARE(four[std::size_t{704} * 368], std::uint8_t{128});
  }

  // The copy keeps the source's range (the user, 2026-12-24: "ve porque o
  // reducer ainda produz faixa Limitada (TV)"): black and white stay where
  // they were, and only a change of range moves them.
  void theRangeIsTheSources_data() {
    QTest::addColumn<bool>("full_in");
    QTest::addColumn<bool>("full_out");
    QTest::addColumn<int>("level");
    QTest::addColumn<int>("made");
    QTest::newRow("full white") << true << true << 255 << 255;
    QTest::newRow("full black") << true << true << 0 << 0;
    QTest::newRow("limited white") << false << false << 235 << 235;
    QTest::newRow("full to limited") << true << false << 255 << 235;
  }
  void theRangeIsTheSources() {
    QFETCH(bool, full_in);
    QFETCH(bool, full_out);
    QFETCH(int, level);
    QFETCH(int, made);
    const Frame source = film(1280, 720, 0, false);
    for (int y = 0; y < source->height; ++y) {
      std::memset(source->data[0] +
                      static_cast<std::ptrdiff_t>(y) * source->linesize[0],
                  level, static_cast<std::size_t>(source->width));
    }
    auto scaler = Scaler::open(1280, 720, AV_PIX_FMT_YUV420P,
                               full_in ? AVCOL_RANGE_JPEG : AVCOL_RANGE_MPEG,
                               AVCOL_SPC_BT709, 640, 360, 4, full_out);
    QVERIFY(scaler.has_value());
    std::vector<std::uint8_t> out(std::size_t{640} * 360 * 3 / 2);
    QVERIFY(
        scaler->scale(*source, out.data(), out.size(), {640, 360}).has_value());
    QVERIFY2(std::abs(int{out[std::size_t{640} * 180 + 320]} - made) <= 1,
             qPrintable(QString::number(out[std::size_t{640} * 180 + 320])));
  }

  void whatSaysFullRange() {
    using vreduce::is_full_range;
    QVERIFY(is_full_range(AVCOL_RANGE_JPEG, AV_PIX_FMT_YUV420P));
    QVERIFY(is_full_range(AVCOL_RANGE_UNSPECIFIED, AV_PIX_FMT_YUVJ420P));
    QVERIFY(!is_full_range(AVCOL_RANGE_MPEG, AV_PIX_FMT_YUV420P));
    QVERIFY(!is_full_range(AVCOL_RANGE_UNSPECIFIED, AV_PIX_FMT_YUV420P));
  }

  void aBufferTooSmallIsAnError() {
    const Frame source = film(1280, 720, 0, false);
    auto scaler = Scaler::open(1280, 720, AV_PIX_FMT_YUV420P, AVCOL_RANGE_MPEG,
                               AVCOL_SPC_BT709, 640, 360);
    QVERIFY(scaler.has_value());
    std::vector<std::uint8_t> small(std::size_t{640} * 360);
    QVERIFY(!scaler->scale(*source, small.data(), small.size(), {640, 360})
                 .has_value());
  }

  // Both moments of each interlaced frame come out, each a whole picture of
  // its own time (the user, 2026-12-23: "com pixel progressivo").
  void eachMomentBecomesAWholeFrame() {
    const Frame first = film(640, 360, 0, true);
    // As filmed, it is neither moment.
    QVERIFY(distance(*first, 0) > 10);
    QVERIFY(distance(*first, 1) > 10);
    const std::vector<Frame> out = through(*first, true, true);
    QCOMPARE(out.size(), std::size_t{2 * kFrames});
    for (std::size_t i = 2; i + 2 < out.size(); ++i) {
      const AVFrame& frame = *out[i];
      QVERIFY2(distance(frame, static_cast<double>(i)) < 2,
               qPrintable(QString::number(i)));
      QCOMPARE(frame.flags & AV_FRAME_FLAG_INTERLACED, 0);
      // Half a frame apart, in its own time base.
      const double at = static_cast<double>(frame.best_effort_timestamp) *
                        av_q2d(frame.time_base);
      QVERIFY(std::abs(at - static_cast<double>(i) * av_q2d(kTime) / 2) < 1e-6);
    }
  }

  // At a rate that can't double, one whole frame each.
  void orOneWholeFrameForTheTwo() {
    const Frame first = film(640, 360, 0, true);
    const std::vector<Frame> out = through(*first, true, false);
    QCOMPARE(out.size(), std::size_t{kFrames});
    for (std::size_t i = 1; i + 1 < out.size(); ++i) {
      QVERIFY(distance(*out[i], static_cast<double>(2 * i)) < 2);
    }
  }

  // Frames that are whole already, in the middle of others, stay as they are.
  void aWholeFramePassesUntouched() {
    const Frame first = film(640, 360, 0, false);
    const std::vector<Frame> out = through(*first, false, true);
    QCOMPARE(out.size(), std::size_t{kFrames});
    for (std::size_t i = 0; i < out.size(); ++i) {
      const Frame same = film(640, 360, static_cast<int>(i), false);
      for (int y = 0; y < 360; ++y) {
        QVERIFY(std::equal(
            same->data[0] + static_cast<std::ptrdiff_t>(y) * same->linesize[0],
            same->data[0] + static_cast<std::ptrdiff_t>(y) * same->linesize[0] +
                640,
            out[i]->data[0] +
                static_cast<std::ptrdiff_t>(y) * out[i]->linesize[0]));
      }
    }
  }

  void anotherSizeNeedsAnotherOne() {
    const Frame first = film(640, 360, 0, true);
    auto whole = Deinterlacer::open(*first, kTime, true);
    QVERIFY(whole.has_value());
    QVERIFY(whole->takes(*first));
    QVERIFY(!whole->takes(*film(320, 180, 0, true)));
  }

  // Bars sweeping by faster than any film's are still one scene.
  void motionIsNoCut() {
    SceneCut scenes;
    for (int i = 0; i < 40; ++i) {
      QVERIFY2(!scenes.starts(*film(640, 360, i, false), i / 25.0),
               qPrintable(QString::number(i)));
    }
  }

  // A new scene is told from the old one going on, fast motion, a slow fade
  // and a bright flash included.
  void onlyANewSceneIsACut() {
    SceneCut scenes;
    for (int i = 0; i < 40; ++i) {
      QVERIFY(!scenes.starts(*film(640, 360, i / 4.0, false), i / 25.0));
    }
    // Another scene, and it goes on: one cut.
    QVERIFY(scenes.starts(*plain(220), 1.6));
    QVERIFY(!scenes.starts(*plain(221), 1.64));
    for (int level = 220; level > 40; level -= 4) {
      QVERIFY(!scenes.starts(*plain(level), 2 + (220 - level) / 100.0));
    }
    // The flash and the way back from it: one keyframe, not two.
    QVERIFY(scenes.starts(*plain(230), 5));
    QVERIFY(!scenes.starts(*plain(44), 5.04));
    QVERIFY(!scenes.starts(*plain(44), 6));
  }

  // 10-bit frames are read by their own scale.
  void tenBitsToo() {
    SceneCut scenes;
    QVERIFY(!scenes.starts(*plain(60, AV_PIX_FMT_YUV420P10), 0));
    QVERIFY(!scenes.starts(*plain(62, AV_PIX_FMT_YUV420P10), 0.04));
    QVERIFY(scenes.starts(*plain(200, AV_PIX_FMT_YUV420P10), 1));
    // The same light in 8 bits is the same scene.
    QVERIFY(!scenes.starts(*plain(200), 2));
  }

 private:
  static constexpr int kFrames = 8;

  /** A frame of one light, level being of 8 bits. */
  static Frame plain(int level, AVPixelFormat format = AV_PIX_FMT_YUV420P) {
    Frame frame = vreduce::make_frame();
    frame->width = 640;
    frame->height = 360;
    frame->format = format;
    if (av_frame_get_buffer(frame.get(), 0) < 0) return nullptr;
    for (int y = 0; y < 360; ++y) {
      std::uint8_t* const row =
          frame->data[0] + static_cast<std::ptrdiff_t>(y) * frame->linesize[0];
      if (format == AV_PIX_FMT_YUV420P) {
        std::memset(row, level, 640);
        continue;
      }
      const auto wide = static_cast<std::uint16_t>(level * 4);
      for (std::ptrdiff_t x = 0; x < 640; ++x) {
        std::memcpy(row + 2 * x, &wide, sizeof(wide));
      }
    }
    return frame;
  }

  /** kFrames of the scene through a deinterlacer, to its end. */
  static std::vector<Frame> through(const AVFrame& like, bool interlaced,
                                    bool every_field) {
    std::vector<Frame> all;
    auto whole = Deinterlacer::open(like, kTime, every_field);
    if (!whole) {
      qWarning("%s", whole.error().message.c_str());
      return all;
    }
    for (int i = 0; i <= kFrames; ++i) {
      const Frame frame =
          i < kFrames ? film(like.width, like.height, i, interlaced) : nullptr;
      auto out = whole->run(frame.get());
      if (!out) {
        qWarning("%s", out.error().message.c_str());
        return {};
      }
      std::ranges::move(*out, std::back_inserter(all));
    }
    return all;
  }
};

QTEST_GUILESS_MAIN(TestReduceFrames)
#include "tst_reduceframes.moc"
