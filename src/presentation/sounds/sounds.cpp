// SPDX-License-Identifier: BSD-3-Clause

#include "sounds.h"

#include <QByteArray>
#include <QDataStream>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QIODevice>
#include <QMetaObject>
#include <QObject>
#include <QSoundEffect>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QUrl>
#include <array>
#include <bit>
#include <cstdint>
#include <expected>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <utility>

#include "loudness.h"
#include "opusfile.h"
#include "owl/async/registry.h"
#include "owl/external/qt/async/thread.h"
#include "resourceaddresses.h"

/** The sounds' resource, which a static library must ask for by name; the
 * macro only works outside every namespace. */
static void initSoundsResource() { Q_INIT_RESOURCE(sounds); }

namespace owl::presentation::sounds {

namespace {

/** The folders' names, which are the resource's too. */
constexpr auto kFolders = std::to_array<SoundFolder>({
    {Sound::kAdvance, "advance"},
    {Sound::kBack, "back"},
    {Sound::kClick, "click"},
    {Sound::kMenu, "menu"},
    {Sound::kSwitchOn, "switch-on"},
    {Sound::kSwitchOff, "switch-off"},
    {Sound::kDownloaded, "downloaded"},
    {Sound::kConverted, "converted"},
    {Sound::kRemoved, "removed"},
    {Sound::kFailed, "failed"},
    {Sound::kStart, "start"},
});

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
    const std::string& address) {
  QFile file(QString::fromStdString(address));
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

/**
 * The thread and what lives in it. A QSoundEffect belongs to the thread that
 * made it, so they are made, played and destroyed there; desk_ is only where
 * the requests are posted.
 */
class Sounds::Voice {
 public:
  explicit Voice(Report report)
      : report_(report),
        thread_(owl::async::thread<QThread>::create("sounds", [this] {
          // Returns at once if the thread was already asked to die.
          QEventLoop().exec();
          effects_.clear();
        })) {
    desk_.moveToThread(thread_.get());
    thread_->start();
  }

  void play(Sound sound, const std::string& address) {
    QMetaObject::invokeMethod(
        &desk_, [this, sound, address] { playHere(sound, address); },
        Qt::QueuedConnection);
  }

 private:
  void playHere(Sound sound, const std::string& address) {
    const owl::async::Busy busy("playing a sound");
    auto& effect = effects_[address];
    std::string error;
    if (!effect) {
      auto loaded = load(address);
      if (loaded) {
        effect = std::move(*loaded);
      } else {
        error = address + ": " + loaded.error();
      }
    }
    // Still loading, it plays as soon as it is ready.
    if (effect) effect->play();
    if (report_ != nullptr) report_(sound, error);
  }

  Report report_;
  QObject desk_;
  /** By address; the thread's alone. */
  std::map<std::string, std::unique_ptr<QSoundEffect>> effects_;
  /** Last: it ends before what it uses. */
  std::unique_ptr<owl::async::thread<QThread>> thread_;
};

std::span<const SoundFolder> soundFolders() { return kFolders; }

Sounds::Sounds(Report report) : report_(report) {
  initSoundsResource();
  for (const SoundFolder& folder : kFolders) {
    const QDir files(QStringLiteral(OWL_SOUNDS) +
                     QString::fromLatin1(folder.name));
    const QStringList names = files.entryList(QDir::Files, QDir::Name);
    for (const QString& name : names) {
      folders_[folder.sound].files.push_back(
          files.filePath(name).toStdString());
    }
  }
}

Sounds::~Sounds() = default;

bool Sounds::has(Sound sound) const { return folders_.contains(sound); }

bool Sounds::play(Sound sound) {
  const auto found = folders_.find(sound);
  if (found == folders_.end()) return false;
  Folder& folder = found->second;
  if (!voice_) voice_ = std::make_unique<Voice>(report_);
  voice_->play(sound, folder.files[folder.next]);
  folder.next = (folder.next + 1) % folder.files.size();
  return true;
}

}  // namespace owl::presentation::sounds
