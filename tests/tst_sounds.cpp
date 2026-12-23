// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QFile>
#include <QTest>
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdlib>
#include <span>

#include "addresses.h"
#include "opusfile.h"
#include "sounds.h"

using owl::presentation::sounds::decodeOpusFile;
using owl::presentation::sounds::Pcm;

namespace {

std::span<const unsigned char> bytesOf(const QByteArray& file) {
  return std::span(std::bit_cast<const unsigned char*>(file.constData()),
                   static_cast<std::size_t>(file.size()));
}

}  // namespace

// libsounds.a (the user, 2026-12-23: "cria a libsounds.a e toca ao avançar
// na navegação", "Usa o libopus no vcpkg"): the sounds are inside the library
// and libopus decodes them whole.
class TestSounds : public QObject {
  Q_OBJECT

  // Its resource, there once a Sounds was made.
  owl::presentation::sounds::Sounds sounds_;

  static QByteArray read(const QString& address) {
    QFile file(address);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
  }

 private slots:
  void theSoundsDecode_data() {
    QTest::addColumn<QString>("address");
    QTest::addColumn<int>("channels");
    QTest::addColumn<int>("milliseconds");
    QTest::newRow("advance") << QStringLiteral(OWL_SOUND_ADVANCE) << 2 << 600;
    QTest::newRow("click") << QStringLiteral(OWL_SOUND_CLICK) << 1 << 26;
  }

  // Whole, to the sample: the encoder's padding is gone.
  void theSoundsDecode() {
    QFETCH(const QString, address);
    QFETCH(const int, channels);
    QFETCH(const int, milliseconds);
    const QByteArray file = read(address);
    QVERIFY(!file.isEmpty());
    const auto pcm = decodeOpusFile(bytesOf(file));
    QVERIFY2(pcm, pcm ? "" : pcm.error().c_str());
    QCOMPARE(pcm->channels, channels);
    QCOMPARE(static_cast<int>(pcm->samples.size()),
             Pcm::kRate * milliseconds / 1000 * channels);
    const auto loudest = std::ranges::max(
        pcm->samples, {}, [](std::int16_t value) { return std::abs(value); });
    QVERIFY(std::abs(loudest) > 5000);
  }

  // A file cut anywhere, or no file of the kind: refused or shorter, never
  // read past its end.
  void aBrokenFileIsRefused() {
    const QByteArray file = read(QStringLiteral(OWL_SOUND_ADVANCE));
    QVERIFY(!decodeOpusFile({}));
    QVERIFY(!decodeOpusFile(bytesOf(QByteArray(500, 'x'))));
    for (qsizetype size = 1; size < file.size(); size += 97)
      QVERIFY(!decodeOpusFile(bytesOf(file.first(size))));
  }

  void theyStart() {
    using owl::presentation::sounds::Sound;
    for (const Sound sound : {Sound::kAdvance, Sound::kClick}) {
      const auto started = sounds_.play(sound);
      QVERIFY2(started, started ? "" : started.error().c_str());
    }
  }
};

QTEST_MAIN(TestSounds)
#include "tst_sounds.moc"
