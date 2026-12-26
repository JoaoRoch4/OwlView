// SPDX-License-Identifier: BSD-3-Clause

#include "emojinames.h"

#include <array>
#include <cstdint>

namespace owl::presentation::ui {

namespace {

// Easy to tell apart at a list's size, each one code point drawn in colour by
// itself (no variation selector), and in every Android the app runs on.
constexpr auto kEmoji = std::to_array<char32_t>({
    U'🐶', U'🐱', U'🦊', U'🐻', U'🐼', U'🐨', U'🐯', U'🦁',  //
    U'🐮', U'🐷', U'🐸', U'🐵', U'🐔', U'🐧', U'🦉', U'🦄',  //
    U'🐝', U'🦋', U'🐢', U'🐙', U'🦀', U'🐬', U'🐳', U'🦈',  //
    U'🐊', U'🦒', U'🐘', U'🦔', U'🌵', U'🌲', U'🌴', U'🌻',  //
    U'🍄', U'🍎', U'🍋', U'🍇', U'🍓', U'🍉', U'🍍', U'🥑',  //
    U'🌽', U'🥕', U'🍕', U'🍔', U'🍩', U'🍪', U'🎂', U'🍭',  //
    U'⚽', U'🏀', U'🎸', U'🎺', U'🎨', U'🎲', U'🎯', U'🎈',  //
    U'🎁', U'🚀', U'🚗', U'🚲', U'⛵', U'🚂', U'🔑', U'💎',  //
});
// 64 of them, four in a name: 16.7 million names before two must share.
static_assert(kEmoji.size() == 64);
constexpr int kInAName = 4;

// A number for a name, the same in every run: qHash() is seeded anew each
// time the app starts. FNV-1a over the letters, then mixed (MurmurHash3's
// last step), or names that differ only at the end would share most emoji.
std::uint64_t numberOf(const QString& name) {
  std::uint64_t number = 0xcbf29ce484222325;
  for (const QChar letter : name) {
    number ^= letter.unicode();
    number *= 0x100000001b3;
  }
  number ^= number >> 33;
  number *= 0xff51afd7ed558ccd;
  number ^= number >> 33;
  return number;
}

}  // namespace

QString emojiName(const QString& name) {
  if (name.isEmpty()) return {};
  std::uint64_t number = numberOf(name);
  std::array<char32_t, kInAName> picked{};
  for (char32_t& emoji : picked) {
    emoji = kEmoji[number % kEmoji.size()];
    number /= kEmoji.size();
  }
  return QString::fromUcs4(picked.data(), kInAName);
}

QString EmojiNames::of(const QString& name) { return emojiName(name); }

QString EmojiNames::inPath(const QString& text, const QUrl& source) {
  const QString name = source.fileName(QUrl::FullyDecoded);
  // Replacing an empty text would put emoji between all the letters.
  if (name.isEmpty()) return text;
  QString shown = text;
  return shown.replace(name, emojiName(name));
}

}  // namespace owl::presentation::ui

#include "moc_emojinames.cpp"  // IWYU pragma: keep
