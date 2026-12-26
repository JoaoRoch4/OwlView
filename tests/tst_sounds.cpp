// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QThread>
#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <string_view>
#include <vector>

#include "loudness.h"
#include "opusfile.h"
#include "owl/async/registry.h"
#include "resourceaddresses.h"
#include "sounds.h"

using owl::presentation::sounds::decodeOpusFile;
using owl::presentation::sounds::kLoudness;
using owl::presentation::sounds::level;
using owl::presentation::sounds::loudnessOf;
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
    QTest::newRow("advance")
        << QStringLiteral(OWL_SOUNDS "advance/juniorsoundays.opus") << 2 << 600;
    QTest::newRow("back") << QStringLiteral(OWL_SOUNDS
                                            "back/arnav-geddada.opus")
                          << 1 << 750;
    QTest::newRow("click") << QStringLiteral(OWL_SOUNDS "click/denielcz.opus")
                           << 1 << 26;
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

  // "Equaliza os soms pelo app": the same loudness for all, whatever is in
  // the folders; a click, too sharp to get there, as loud as its peak lets it.
  void theSoundsAreAsLoudAsEachOther() {
    QDirIterator files(QStringLiteral(OWL_SOUNDS), QDir::Files,
                       QDirIterator::Subdirectories);
    int count = 0;
    while (files.hasNext()) {
      const QString address = files.next();
      auto pcm = decodeOpusFile(bytesOf(read(address)));
      QVERIFY2(pcm, qPrintable(address));
      level(*pcm);
      const double loudness = loudnessOf(*pcm);
      QVERIFY2(std::abs(loudness - kLoudness) < 3.0,
               qPrintable(address + QStringLiteral(": %1 dB").arg(loudness)));
      ++count;
    }
    QVERIFY(count >= 3);
  }

  // Quiet or loud, one level; no peak past the limit; silence stays silence.
  void aSoundIsBroughtToTheLevel() {
    for (const std::int16_t height : {300, 3000, 30000}) {
      Pcm pcm{.channels = 1, .samples = {}};
      for (int i = 0; i < Pcm::kRate / 5; ++i)
        pcm.samples.push_back(
            i / 24 % 2 == 0 ? height : static_cast<std::int16_t>(-height));
      level(pcm);
      QVERIFY(std::abs(loudnessOf(pcm) - kLoudness) < 0.1);
    }
    Pcm click{.channels = 1, .samples = {0, 20000, -20000, 0}};
    level(click);
    QVERIFY(std::abs(click.samples[1] - 29205) <= 1);
    Pcm silence{.channels = 2, .samples = std::vector<std::int16_t>(960)};
    level(silence);
    QCOMPARE(silence.samples, std::vector<std::int16_t>(960));
  }

  // A file cut anywhere, or no file of the kind: refused or shorter, never
  // read past its end.
  void aBrokenFileIsRefused() {
    const QByteArray file =
        read(QStringLiteral(OWL_SOUNDS "advance/juniorsoundays.opus"));
    QVERIFY(!decodeOpusFile({}));
    QVERIFY(!decodeOpusFile(bytesOf(QByteArray(500, 'x'))));
    for (qsizetype size = 1; size < file.size(); size += 97)
      QVERIFY(!decodeOpusFile(bytesOf(file.first(size))));
  }

  // A folder for each situation ("cria várias pastas para várias situações
  // para colocar um som"), none without a line of the table, each sound in it
  // playing in its turn; an empty one has nothing to play.
  void aFolderForEachSituation() {
    QStringList named;
    for (const auto& folder : owl::presentation::sounds::soundFolders()) {
      const QString name = QString::fromLatin1(folder.name);
      named.append(name);
      const QStringList files = QDir(QStringLiteral(OWL_SOUNDS) + name)
                                    .entryList(QDir::Files, QDir::Name);
      QCOMPARE(sounds_.has(folder.sound), !files.isEmpty());
      for (int turn = 0; turn <= files.size(); ++turn) {
        QCOMPARE(sounds_.play(folder.sound), !files.isEmpty());
      }
    }
    named.sort();
    QCOMPARE(QDir(QStringLiteral(SOUNDS_SOURCE_DIR))
                 .entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name),
             named);
  }

  // "Coloca os soms na própria thread": one thread, "sounds", there from the
  // first sound until the Sounds goes; it does the playing, none fails, and
  // what is still waiting when it goes is no trouble.
  void inTheirOwnThread() {
    static std::atomic<int> played;
    static std::atomic<int> failed;
    static std::atomic<bool> on_this_thread;
    played = 0;
    failed = 0;
    on_this_thread = false;
    const auto running = [] {
      return std::ranges::count(owl::async::threads(), "sounds",
                                &owl::async::ThreadInfo::name);
    };
    // sounds_'s own first: it is on the list once it runs, not once made, and
    // came late now and then (2026-12-26: 2 counted here, one of them its).
    QVERIFY(sounds_.play(owl::presentation::sounds::Sound::kClick));
    QTRY_VERIFY(running() == 1);
    const auto before = running();
    {
      owl::presentation::sounds::Sounds sounds(
          [](owl::presentation::sounds::Sound, std::string_view error) {
            ++(error.empty() ? played : failed);
            if (QThread::isMainThread()) on_this_thread = true;
          });
      QCOMPARE(running(), before);
      for (int i = 0; i < 2; ++i) {
        QVERIFY(sounds.play(owl::presentation::sounds::Sound::kAdvance));
        QVERIFY(sounds.play(owl::presentation::sounds::Sound::kClick));
      }
      QTRY_COMPARE(played.load(), 4);
      QCOMPARE(running(), before + 1);
      QVERIFY(sounds.play(owl::presentation::sounds::Sound::kBack));
    }
    QCOMPARE(running(), before);
    QCOMPARE(failed.load(), 0);
    QVERIFY(!on_this_thread);
  }
};

QTEST_MAIN(TestSounds)
#include "tst_sounds.moc"
