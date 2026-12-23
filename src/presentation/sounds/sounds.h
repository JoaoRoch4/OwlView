// SPDX-License-Identifier: BSD-3-Clause

#ifndef SOUNDS_H
#define SOUNDS_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace owl::presentation::sounds {

/**
 * When the app sounds: each a folder of src/presentation/sounds/ (the user,
 * 2026-12-23: "cria várias pastas para várias situações para colocar um
 * som"). README.md there says when each one plays.
 */
enum class Sound : std::uint8_t {
  kAdvance,    /**< A step forward in the navigation. */
  kBack,       /**< Back to a place before. */
  kClick,      /**< A button. */
  kMenu,       /**< A menu or a dialog opens. */
  kSwitchOn,   /**< A setting switched on. */
  kSwitchOff,  /**< And off. */
  kDownloaded, /**< A download saved. */
  kConverted,  /**< A conversion done. */
  kRemoved,    /**< A file or a folder deleted. */
  kFailed,     /**< Something went wrong. */
  kStart,      /**< The app opened. */
};

/** A sound and its folder's name. */
struct SoundFolder {
  Sound sound;
  const char* name;
};

/** Every sound's folder. */
std::span<const SoundFolder> soundFolders();

/**
 * Plays the sounds built into libsounds.a: every .opus of a sound's folder,
 * one at each time in their names' order. In a thread of their own (the user,
 * 2026-12-23: "Coloca os soms na própria thread"), "sounds", which the first
 * play() starts: reading, decoding, leveling and the phone's audio stream all
 * happen there, and the caller only hands the request over. Each file is
 * decoded once and kept in a QSoundEffect: its stream rests while nothing
 * sounds, and it takes no audio focus, so what plays goes on.
 *
 * Its own calls are for one thread, the GUI's.
 */
class Sounds {
 public:
  /**
   * Told, on the sounds' thread, how each play() went: error is empty when
   * the sound started. A plain function, as it may outlive its caller's
   * interest.
   */
  using Report = void (*)(Sound sound, std::string_view error);

  explicit Sounds(Report report = nullptr);
  /** Waits for the thread, which ends after the file it is at. */
  ~Sounds();
  Sounds(const Sounds&) = delete;
  Sounds& operator=(const Sounds&) = delete;

  /** Whether sound's folder has any file. */
  bool has(Sound sound) const;
  /** Hands sound to the thread; false when it has no file. */
  bool play(Sound sound);

 private:
  class Voice;
  struct Folder {
    std::vector<std::string> files; /**< Their addresses. */
    std::size_t next = 0;
  };

  Report report_;
  std::map<Sound, Folder> folders_; /**< Those with a file. */
  std::unique_ptr<Voice> voice_;    /**< Since the first play(). */
};

}  // namespace owl::presentation::sounds

#endif  // SOUNDS_H
