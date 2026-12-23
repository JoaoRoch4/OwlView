// SPDX-License-Identifier: BSD-3-Clause

#ifndef SOUNDS_H
#define SOUNDS_H

#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

class QSoundEffect;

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
 * one at each time in their names' order. Each is decoded once, the first
 * time it plays, and kept in a QSoundEffect: its audio stream rests while
 * nothing sounds, and it takes no audio focus, so what plays goes on. For the
 * GUI thread.
 */
class Sounds {
 public:
  Sounds();
  ~Sounds();
  Sounds(const Sounds&) = delete;
  Sounds& operator=(const Sounds&) = delete;

  /** Whether sound's folder has any file. */
  bool has(Sound sound) const;
  /** Starts sound; why not, when it has no file or it can't be decoded. */
  [[nodiscard]] std::expected<void, std::string> play(Sound sound);

 private:
  /** One file, decoded when it first plays. */
  struct Clip {
    std::string address;
    std::unique_ptr<QSoundEffect> effect;
  };
  struct Folder {
    std::vector<Clip> clips;
    std::size_t next = 0;
  };

  std::map<Sound, Folder> folders_; /**< Those with a file. */
};

}  // namespace owl::presentation::sounds

#endif  // SOUNDS_H
