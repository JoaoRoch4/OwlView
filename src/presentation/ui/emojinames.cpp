// SPDX-License-Identifier: BSD-3-Clause

#include "emojinames.h"

#include <QList>
#include <algorithm>
#include <array>
#include <cstdint>

#include "mediakind.h"

namespace owl::presentation::ui {

namespace {

// Easy to tell apart at a list's size, each one code point drawn in colour by
// itself (no variation selector). Their drawings are emoji/owl-emoji.ttf's: a
// change here, and emoji/make_emoji.py makes it again.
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
// Two emoji are as wide as five letters: 2.2 to 2.9 letters to one, in names
// of files as phones, browsers and cameras make them, in two sans serifs
// (2026-12-26).
constexpr qsizetype kEmojiWide = 2;
constexpr qsizetype kLettersWide = 5;
// One alone is the same for one name in 64, and short names come in series
// (1.png, 2.png).
constexpr qsizetype kFewest = 2;

// A number for a name, the same in every run: qHash() is seeded anew each
// time the app starts. FNV-1a over the letters.
std::uint64_t numberOf(const QString& name) {
  std::uint64_t number = 0xcbf29ce484222325;
  for (const QChar letter : name) {
    number ^= letter.unicode();
    number *= 0x100000001b3;
  }
  return number;
}

// The next of a series of numbers that look drawn by lot, from the last one
// (SplitMix64). Every emoji hangs on the whole name, none on a letter of it.
std::uint64_t nextOf(std::uint64_t& state) {
  state += 0x9e3779b97f4a7c15;
  std::uint64_t number = state;
  number = (number ^ (number >> 30)) * 0xbf58476d1ce4e5b9;
  number = (number ^ (number >> 27)) * 0x94d049bb133111eb;
  return number ^ (number >> 31);
}

// Where a media file's extension starts, its dot; the end of the name with
// none. Only one the app knows: after another dot there may be a word.
qsizetype extensionAt(const QString& name) {
  const qsizetype dot = name.lastIndexOf(QLatin1Char('.'));
  const bool media = dot > 0 && owl::media::formats::mediaKindOf(name) !=
                                    owl::media::formats::MediaKind::kNone;
  return media ? dot : name.size();
}

}  // namespace

QString emojiName(const QString& name) {
  if (name.isEmpty()) return {};
  const qsizetype letters = extensionAt(name);
  const qsizetype count = std::max(
      kFewest, (letters * kEmojiWide + kLettersWide / 2) / kLettersWide);
  std::uint64_t state = numberOf(name);
  QList<char32_t> picked(count);
  for (char32_t& emoji : picked) emoji = kEmoji[nextOf(state) % kEmoji.size()];
  return QString::fromUcs4(picked.constData(), count) + name.sliced(letters);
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
