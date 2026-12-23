// SPDX-License-Identifier: BSD-3-Clause

#include "foldericons.h"

#include <QChar>
#include <QLatin1StringView>
#include <QStringList>
#include <algorithm>
#include <array>

namespace owl::media::formats {

namespace {

struct WordIcon {
  QLatin1StringView word;
  QLatin1StringView icon;
};

/**
 * A word of the folder's name, without accents, and its icon. The first here
 * that the name has wins: what the files are comes before the app they came
 * from ("WhatsApp Video" is a film, "WhatsApp" its logo).
 */
constexpr auto kWordIcons = std::to_array<WordIcon>({
    {QLatin1StringView("dcim"), QLatin1StringView("camera")},
    {QLatin1StringView("camera"), QLatin1StringView("camera")},
    {QLatin1StringView("screenshot"),
     QLatin1StringView("device-mobile-camera")},
    {QLatin1StringView("screenshots"),
     QLatin1StringView("device-mobile-camera")},
    {QLatin1StringView("captura"), QLatin1StringView("device-mobile-camera")},
    {QLatin1StringView("capturas"), QLatin1StringView("device-mobile-camera")},
    {QLatin1StringView("screen"), QLatin1StringView("monitor-play")},
    {QLatin1StringView("tela"), QLatin1StringView("monitor-play")},
    {QLatin1StringView("gif"), QLatin1StringView("gif")},
    {QLatin1StringView("gifs"), QLatin1StringView("gif")},
    {QLatin1StringView("sticker"), QLatin1StringView("sticker")},
    {QLatin1StringView("stickers"), QLatin1StringView("sticker")},
    {QLatin1StringView("figurinhas"), QLatin1StringView("sticker")},
    {QLatin1StringView("memes"), QLatin1StringView("sticker")},
    {QLatin1StringView("webtoon"), QLatin1StringView("book-open")},
    {QLatin1StringView("webtoons"), QLatin1StringView("book-open")},
    {QLatin1StringView("manga"), QLatin1StringView("book-open")},
    {QLatin1StringView("mangas"), QLatin1StringView("book-open")},
    {QLatin1StringView("comic"), QLatin1StringView("book-open")},
    {QLatin1StringView("comics"), QLatin1StringView("book-open")},
    {QLatin1StringView("quadrinhos"), QLatin1StringView("book-open")},
    {QLatin1StringView("hq"), QLatin1StringView("book-open")},
    {QLatin1StringView("hqs"), QLatin1StringView("book-open")},
    {QLatin1StringView("books"), QLatin1StringView("book-open")},
    {QLatin1StringView("livros"), QLatin1StringView("book-open")},
    {QLatin1StringView("movie"), QLatin1StringView("film-strip")},
    {QLatin1StringView("movies"), QLatin1StringView("film-strip")},
    {QLatin1StringView("video"), QLatin1StringView("film-strip")},
    {QLatin1StringView("videos"), QLatin1StringView("film-strip")},
    {QLatin1StringView("filme"), QLatin1StringView("film-strip")},
    {QLatin1StringView("filmes"), QLatin1StringView("film-strip")},
    {QLatin1StringView("series"), QLatin1StringView("film-strip")},
    {QLatin1StringView("anime"), QLatin1StringView("film-strip")},
    {QLatin1StringView("animes"), QLatin1StringView("film-strip")},
    {QLatin1StringView("podcasts"), QLatin1StringView("headphones")},
    {QLatin1StringView("audiobooks"), QLatin1StringView("headphones")},
    {QLatin1StringView("recordings"), QLatin1StringView("microphone")},
    {QLatin1StringView("recorder"), QLatin1StringView("microphone")},
    {QLatin1StringView("gravacoes"), QLatin1StringView("microphone")},
    {QLatin1StringView("voice"), QLatin1StringView("microphone")},
    {QLatin1StringView("voz"), QLatin1StringView("microphone")},
    {QLatin1StringView("ringtones"), QLatin1StringView("phone")},
    {QLatin1StringView("toques"), QLatin1StringView("phone")},
    {QLatin1StringView("notifications"), QLatin1StringView("bell")},
    {QLatin1StringView("notificacoes"), QLatin1StringView("bell")},
    {QLatin1StringView("alarms"), QLatin1StringView("alarm")},
    {QLatin1StringView("alarmes"), QLatin1StringView("alarm")},
    {QLatin1StringView("music"), QLatin1StringView("music-notes")},
    {QLatin1StringView("musica"), QLatin1StringView("music-notes")},
    {QLatin1StringView("musicas"), QLatin1StringView("music-notes")},
    {QLatin1StringView("audio"), QLatin1StringView("music-notes")},
    {QLatin1StringView("audios"), QLatin1StringView("music-notes")},
    {QLatin1StringView("songs"), QLatin1StringView("music-notes")},
    {QLatin1StringView("art"), QLatin1StringView("palette")},
    {QLatin1StringView("arte"), QLatin1StringView("palette")},
    {QLatin1StringView("artes"), QLatin1StringView("palette")},
    {QLatin1StringView("drawings"), QLatin1StringView("palette")},
    {QLatin1StringView("desenhos"), QLatin1StringView("palette")},
    {QLatin1StringView("nature"), QLatin1StringView("tree")},
    {QLatin1StringView("natureza"), QLatin1StringView("tree")},
    {QLatin1StringView("travel"), QLatin1StringView("airplane")},
    {QLatin1StringView("viagem"), QLatin1StringView("airplane")},
    {QLatin1StringView("viagens"), QLatin1StringView("airplane")},
    {QLatin1StringView("family"), QLatin1StringView("users")},
    {QLatin1StringView("familia"), QLatin1StringView("users")},
    {QLatin1StringView("games"), QLatin1StringView("game-controller")},
    {QLatin1StringView("jogos"), QLatin1StringView("game-controller")},
    {QLatin1StringView("favorites"), QLatin1StringView("heart")},
    {QLatin1StringView("favoritos"), QLatin1StringView("heart")},
    {QLatin1StringView("picture"), QLatin1StringView("image")},
    {QLatin1StringView("pictures"), QLatin1StringView("image")},
    {QLatin1StringView("image"), QLatin1StringView("image")},
    {QLatin1StringView("images"), QLatin1StringView("image")},
    {QLatin1StringView("imagem"), QLatin1StringView("image")},
    {QLatin1StringView("imagens"), QLatin1StringView("image")},
    {QLatin1StringView("photo"), QLatin1StringView("image")},
    {QLatin1StringView("photos"), QLatin1StringView("image")},
    {QLatin1StringView("foto"), QLatin1StringView("image")},
    {QLatin1StringView("fotos"), QLatin1StringView("image")},
    {QLatin1StringView("gallery"), QLatin1StringView("image")},
    {QLatin1StringView("galeria"), QLatin1StringView("image")},
    {QLatin1StringView("wallpapers"), QLatin1StringView("image")},
    {QLatin1StringView("documents"), QLatin1StringView("file-text")},
    {QLatin1StringView("documentos"), QLatin1StringView("file-text")},
    {QLatin1StringView("backup"), QLatin1StringView("archive-box")},
    {QLatin1StringView("backups"), QLatin1StringView("archive-box")},
    {QLatin1StringView("trash"), QLatin1StringView("trash")},
    {QLatin1StringView("lixeira"), QLatin1StringView("trash")},
    {QLatin1StringView("whatsapp"), QLatin1StringView("whatsapp-logo")},
    {QLatin1StringView("telegram"), QLatin1StringView("telegram-logo")},
    {QLatin1StringView("instagram"), QLatin1StringView("instagram-logo")},
    {QLatin1StringView("facebook"), QLatin1StringView("facebook-logo")},
    {QLatin1StringView("messenger"), QLatin1StringView("messenger-logo")},
    {QLatin1StringView("twitter"), QLatin1StringView("twitter-logo")},
    {QLatin1StringView("tiktok"), QLatin1StringView("tiktok-logo")},
    {QLatin1StringView("youtube"), QLatin1StringView("youtube-logo")},
    {QLatin1StringView("reddit"), QLatin1StringView("reddit-logo")},
    {QLatin1StringView("discord"), QLatin1StringView("discord-logo")},
    {QLatin1StringView("pinterest"), QLatin1StringView("pinterest-logo")},
    {QLatin1StringView("bluetooth"), QLatin1StringView("bluetooth")},
    {QLatin1StringView("download"), QLatin1StringView("download-simple")},
    {QLatin1StringView("downloads"), QLatin1StringView("download-simple")},
    {QLatin1StringView("android"), QLatin1StringView("android-logo")},
});

/** name's words, in lower case and without accents: "Vídeos_2" is "videos". */
QStringList wordsOf(const QString& name) {
  QStringList words{QString()};
  for (const QChar c : name.normalized(QString::NormalizationForm_D)) {
    if (c.isMark()) continue;
    if (c.isLetter()) {
      words.last() += c.toLower();
    } else if (!words.constLast().isEmpty()) {
      words.append(QString());
    }
  }
  return words;
}

}  // namespace

QString FolderIcons::nameOf(const QString& folder, bool opened) {
  const QStringList words = wordsOf(folder);
  const auto* own = std::ranges::find_if(
      kWordIcons,
      [&words](const WordIcon& entry) { return words.contains(entry.word); });
  if (own != kWordIcons.end()) return QLatin1StringView("folders/") + own->icon;
  return opened ? QStringLiteral("folder_open")
                : QStringLiteral("folder_closed");
}

}  // namespace owl::media::formats

#include "moc_foldericons.cpp"  // IWYU pragma: keep
