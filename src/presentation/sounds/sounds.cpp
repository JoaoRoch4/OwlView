// SPDX-License-Identifier: BSD-3-Clause

#include "sounds.h"

#include <QByteArray>
#include <QDataStream>
#include <QFile>
#include <QIODevice>
#include <QSoundEffect>
#include <QString>
#include <QUrl>
#include <algorithm>
#include <array>
#include <bit>
#include <span>

#include "addresses.h"
#include "loudness.h"
#include "opusfile.h"

/** The sounds' resource, which a static library must ask for by name; the
 * macro only works outside every namespace. */
static void initSoundsResource() { Q_INIT_RESOURCE(sounds); }

namespace owl::presentation::sounds {

namespace {

/** pcm as a WAV file, the one format QSoundEffect reads without a decoder. */
QByteArray wavOf(const Pcm& pcm) {
  constexpr quint32 kFormatSize = 16;
  constexpr quint32 kHeaderSize = 36;  // After RIFF's own size.
  constexpr quint16 kPcmFormat = 1;
  constexpr quint16 kBits = 16;
  const auto channels = static_cast<quint16>(pcm.channels);
  const auto frame = static_cast<quint16>(channels * kBits / 8);
  const auto size =
      static_cast<quint32>(pcm.samples.size() * sizeof(std::int16_t));
  QByteArray wav;
  wav.reserve(static_cast<qsizetype>(size) + kHeaderSize + 8);
  QDataStream out(&wav, QIODevice::WriteOnly);
  out.setByteOrder(QDataStream::LittleEndian);
  out.writeRawData("RIFF", 4);
  out << (kHeaderSize + size);
  out.writeRawData("WAVEfmt ", 8);
  out << kFormatSize << kPcmFormat << channels << quint32{Pcm::kRate}
      << quint32{Pcm::kRate} * frame << frame << kBits;
  out.writeRawData("data", 4);
  out << size;
  for (const std::int16_t sample : pcm.samples) out << qint16{sample};
  return wav;
}

/** The sound of a resource, ready to play. */
std::expected<std::unique_ptr<QSoundEffect>, std::string> load(
    const char* address) {
  QFile file(QString::fromLatin1(address));
  if (!file.open(QIODevice::ReadOnly))
    return std::unexpected(file.errorString().toStdString());
  const QByteArray opus = file.readAll();
  // libopus takes unsigned bytes.
  auto pcm = decodeOpusFile(
      std::span(std::bit_cast<const unsigned char*>(opus.constData()),
                static_cast<std::size_t>(opus.size())));
  if (!pcm) return std::unexpected(pcm.error());
  // Every sound as loud as the others.
  level(*pcm);
  auto effect = std::make_unique<QSoundEffect>();
  // QSoundEffect takes a URL only: a data: one spares a file on the disk.
  effect->setSource(QUrl(QStringLiteral("data:audio/wav;base64,") +
                         QString::fromLatin1(wavOf(*pcm).toBase64())));
  return effect;
}

}  // namespace

Sounds::Sounds() { initSoundsResource(); }

Sounds::~Sounds() = default;

std::expected<void, std::string> Sounds::play(Sound sound) {
  struct Entry {
    Sound sound;
    const char* address;
    std::unique_ptr<QSoundEffect> Sounds::* effect;
  };
  static constexpr auto kSounds = std::to_array<Entry>(
      {{Sound::kAdvance, OWL_SOUND_ADVANCE, &Sounds::advance_},
       {Sound::kBack, OWL_SOUND_BACK, &Sounds::back_},
       {Sound::kClick, OWL_SOUND_CLICK, &Sounds::click_}});
  const auto* entry = std::ranges::find(kSounds, sound, &Entry::sound);
  if (entry == kSounds.end()) return std::unexpected("no such sound");
  auto& effect = this->*(entry->effect);
  if (!effect) {
    auto loaded = load(entry->address);
    if (!loaded) return std::unexpected(loaded.error());
    effect = std::move(*loaded);
  }
  // Still loading, it plays as soon as it is ready.
  effect->play();
  return {};
}

}  // namespace owl::presentation::sounds
