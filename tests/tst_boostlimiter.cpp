// SPDX-License-Identifier: BSD-3-Clause

#include <QTest>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <random>
#include <span>
#include <vector>

#include "boostlimiter.h"

using owl::media::playback::BoostLimiter;

namespace {

constexpr int kRate = 48000;

std::vector<float> tone(float level, int frames, int channels = 1) {
  std::vector<float> samples;
  for (int i = 0; i < frames; ++i) {
    const float value =
        level * std::sin(2 * std::numbers::pi_v<float> * 440 *
                         static_cast<float>(i) / static_cast<float>(kRate));
    samples.insert(samples.end(), static_cast<std::size_t>(channels), value);
  }
  return samples;
}

float loudest(std::span<const float> samples) {
  float most = 0;
  for (const float sample : samples) most = std::max(most, std::abs(sample));
  return most;
}

}  // namespace

// The player's louder sound (the user, 2026-12-23: "amplificar um pouco o
// som", "não é para estourar também").
class TestBoostLimiter : public QObject {
  Q_OBJECT

 private slots:
  // The boost off: not a sample changes.
  void offItTouchesNothing() {
    BoostLimiter limiter(2, kRate);
    std::vector<float> samples = tone(1.3F, 4800, 2);
    const std::vector<float> before = samples;
    limiter.process(samples);
    QCOMPARE(samples, before);
  }

  // A quiet sound comes out exactly gain times louder, only later.
  void aQuietSoundIsJustLouder() {
    BoostLimiter limiter(1, kRate);
    limiter.setGain(2);
    std::vector<float> samples = tone(0.2F, kRate);
    const std::vector<float> before = samples;
    limiter.process(samples);
    const auto delay = static_cast<std::size_t>(limiter.delay());
    QVERIFY(delay * 1000 <= std::size_t{kRate} * BoostLimiter::kLookAheadMs);
    // Past the 20 ms the gain takes to come up.
    for (std::size_t i = kRate / 2; i < samples.size(); ++i) {
      QVERIFY(std::abs(samples[i] - 2 * before[i - delay]) < 1e-4F);
    }
  }

  // Whatever comes in, nothing goes over the ceiling: a sound at full
  // scale, one mastered over it, sudden hits out of silence, noise.
  void nothingEverClips_data() {
    QTest::addColumn<float>("gain");
    QTest::newRow("+3 dB") << 1.41F;
    QTest::newRow("+6 dB") << 2.0F;
    QTest::newRow("+9 dB") << 2.82F;
  }

  void nothingEverClips() {
    QFETCH(const float, gain);
    std::vector<float> samples = tone(1, kRate / 2);
    std::ranges::copy(tone(1.5F, kRate / 2), std::back_inserter(samples));
    for (int hit = 0; hit < 20; ++hit) {
      samples.insert(samples.end(), 3000, 0.0F);
      samples.push_back(hit % 2 == 0 ? 1.0F : -1.0F);
    }
    std::minstd_rand random(1);  // The same noise every time.
    std::uniform_real_distribution<float> noise(-1, 1);
    for (int i = 0; i < kRate / 2; ++i) samples.push_back(noise(random));
    BoostLimiter limiter(1, kRate);
    limiter.setGain(gain);
    limiter.process(samples);
    QVERIFY(loudest(samples) <= BoostLimiter::kCeiling);
    QVERIFY(loudest(samples) > 0.9F);  // And uses what there is.
  }

  // Turned down smoothly: a loud tone keeps its shape instead of having its
  // tops cut flat.
  void aLoudToneKeepsItsShape() {
    BoostLimiter limiter(1, kRate);
    limiter.setGain(2);
    std::vector<float> samples = tone(0.9F, kRate);
    const std::vector<float> before = samples;
    limiter.process(samples);
    const auto delay = static_cast<std::size_t>(limiter.delay());
    const float ratio = BoostLimiter::kCeiling / 0.9F;
    for (std::size_t i = kRate / 2; i < samples.size(); ++i) {
      QVERIFY(std::abs(samples[i] - ratio * before[i - delay]) < 0.02F);
    }
  }

  // A hit on one side turns both down the same: the sound doesn't move.
  void theChannelsTurnDownTogether() {
    BoostLimiter limiter(2, kRate);
    limiter.setGain(2);
    std::vector<float> samples;
    for (const float value : tone(1, kRate)) {
      samples.push_back(value);
      samples.push_back(value / 4);
    }
    limiter.process(samples);
    for (std::size_t i = kRate; i < samples.size(); i += 2) {
      QVERIFY(std::abs(samples[i] / 4 - samples[i + 1]) < 1e-5F);
    }
  }

  // The size of the pieces the decoder gives changes nothing.
  void inPiecesItIsTheSame() {
    std::vector<float> whole = tone(0.8F, 9600, 2);
    std::vector<float> pieces = whole;
    BoostLimiter one(2, kRate);
    one.setGain(2);
    one.process(whole);
    BoostLimiter other(2, kRate);
    other.setGain(2);
    const std::span<float> all(pieces);
    for (std::size_t at = 0; at < all.size(); at += 1024 * 2) {
      other.process(
          all.subspan(at, std::min<std::size_t>(1024 * 2, all.size() - at)));
    }
    QCOMPARE(pieces, whole);
  }

  // The choice changed while it plays: no jump between two samples.
  void theGainChangesWithoutAClick() {
    BoostLimiter limiter(1, kRate);
    limiter.setGain(1.41F);
    std::vector<float> samples = tone(0.2F, kRate);
    const std::span<float> all(samples);
    limiter.process(all.first(kRate / 2));
    limiter.setGain(2.82F);
    limiter.process(all.subspan(kRate / 2));
    // The most a 440 Hz tone of this level moves in a sample.
    const float most = 0.2F * 2.82F * 2 * std::numbers::pi_v<float> * 440 /
                       static_cast<float>(kRate);
    for (std::size_t i = kRate / 4; i + 1 < samples.size(); ++i) {
      QVERIFY(std::abs(samples[i + 1] - samples[i]) < most * 1.1F);
    }
  }

  // The whole numbers of a FLAC: louder, and never wrapped around.
  void wholeNumbersToo() {
    BoostLimiter limiter(1, kRate);
    limiter.setGain(2);
    std::vector<std::int16_t> loud(kRate, std::numeric_limits<int16_t>::min());
    limiter.process(loud);
    const auto ceiling =
        static_cast<int>(std::lround(BoostLimiter::kCeiling * 32768));
    QVERIFY(std::ranges::all_of(
        loud, [&](int sample) { return sample <= 0 && sample >= -ceiling; }));
    QVERIFY(loud.back() < -31000);

    BoostLimiter quiet(1, kRate);
    quiet.setGain(2);
    std::vector<std::int32_t> samples(kRate, 1 << 28);
    quiet.process(samples);
    QVERIFY(std::abs(static_cast<double>(samples.back()) / (1 << 29) - 1) <
            1e-3);
  }

  // A broken file's samples don't silence the rest.
  void notANumberIsSilence() {
    BoostLimiter limiter(1, kRate);
    limiter.setGain(2);
    std::vector<float> samples = tone(0.2F, kRate);
    samples[100] = std::numeric_limits<float>::quiet_NaN();
    samples[200] = std::numeric_limits<float>::infinity();
    limiter.process(samples);
    QVERIFY(
        std::ranges::all_of(samples, [](float s) { return std::isfinite(s); }));
    QVERIFY(loudest(std::span(samples).last(kRate / 2)) > 0.39F);
  }
};

QTEST_GUILESS_MAIN(TestBoostLimiter)
#include "tst_boostlimiter.moc"
