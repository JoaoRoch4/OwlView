// SPDX-License-Identifier: BSD-3-Clause

#ifndef SOUNDS_H
#define SOUNDS_H

#include <cstdint>
#include <expected>
#include <memory>
#include <string>

class QSoundEffect;

namespace owl::presentation::sounds {

/** The app's own sounds. */
enum class Sound : std::uint8_t {
  kAdvance, /**< A step forward in the navigation. */
  kBack,    /**< Back to a place before. */
  kClick,   /**< A button. */
};

/**
 * Plays the sounds built into libsounds.a. Each is decoded once, the first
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

  /** Starts sound; why not, when its file can't be decoded. */
  [[nodiscard]] std::expected<void, std::string> play(Sound sound);

 private:
  std::unique_ptr<QSoundEffect> advance_;
  std::unique_ptr<QSoundEffect> back_;
  std::unique_ptr<QSoundEffect> click_;
};

}  // namespace owl::presentation::sounds

#endif  // SOUNDS_H
