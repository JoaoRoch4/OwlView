// SPDX-License-Identifier: BSD-3-Clause

#include "inforeader.h"

#include <owl/async/registry.h>
#include <owl/fileinfo/classify.h>
#include <owl/fileinfo/tags.h>
#include <owl/fileinfo/video/videoinfowindowmodel.h>

#include <QCoreApplication>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <algorithm>
#include <chrono>
#include <string>
#include <utility>

#include "infowriter.h"
#include "mediadb.h"
#include "mediaentry.h"
#include "posttags.h"
#include "searchquery.h"

// In the OwlView every file is read with FFmpeg, TagLib and Exiv2 (the
// user, 2026-12-08): one switched off would make its fields vanish, and a
// file would look like one without them. cmake/owl.cmake stops the
// configure first; this stops a build that got here otherwise.
static_assert(OWL_FFMPEG && OWL_TAGLIB && OWL_EXIV2,
              "the OwlView reads every file with FFmpeg, TagLib and Exiv2: "
              "configure with OWL_FFMPEG, OWL_TAGLIB and OWL_EXIV2 "
              "ON (cmake/owl.cmake)");

namespace owl::media::info {

namespace {

/** FFmpeg gives a link 10 s: past this the watchdog speaks. */
constexpr std::chrono::seconds kReadLimit{15};

/**
 * The tags the app keeps for the file at path in its database (a folder's
 * scan, a download; the user's request of 2026-12-14) after those inside
 * it, each tag's text once; tags made when the file keeps none. Nothing
 * without the database.
 */
void addKeptTags(std::optional<owl::fileinfo::TagData>& tags,
                 const QString& path) {
  const owl::library::database::MediaDb* const db =
      owl::library::database::MediaDb::instance();
  if (db == nullptr) return;
  const QList<owl::library::post::PostTag> kept =
      db->tagsOf({path}).value(path);
  if (kept.isEmpty()) return;
  if (!tags) tags.emplace();
  for (const owl::library::post::PostTag& one : kept) {
    owl::fileinfo::Tag tag{.ns = one.ns.toStdString(),
                           .name = one.name.toStdString()};
    // By the text the window shows: "artist:a" inside a file is a general
    // tag named so (only Hydrus' namespaces are read as such), the same
    // chip as the database's (artist, a).
    const std::string text = tag.text();
    if (std::ranges::none_of(tags->tags,
                             [&text](const owl::fileinfo::Tag& had) {
                               return had.text() == text;
                             })) {
      tags->tags.push_back(std::move(tag));
    }
  }
}

}  // namespace

namespace {

namespace fi = owl::fileinfo;

constexpr InfoReader::Kind readerKind(fi::Kind kind) {
  switch (kind) {
    case fi::Kind::kVideo:
      return InfoReader::Kind::Video;
    case fi::Kind::kAudio:
      return InfoReader::Kind::Audio;
    case fi::Kind::kImage:
      return InfoReader::Kind::Image;
    case fi::Kind::kFile:
      break;
  }
  return InfoReader::Kind::File;
}

bool isWebLink(const QUrl& url) {
  return url.scheme() == QLatin1String("http") ||
         url.scheme() == QLatin1String("https");
}

/** Where the extra sections' numbers start: after owl::fileinfo's. */
constexpr int kExtraSection = 100;

/**
 * What a link or a document says of itself, as the file system would of a
 * file: its name (sources::nameOf(), which reads a content:// document's
 * path too) and extension, and its address as where it came from.
 */
fi::FileInfoData linkFile(const QUrl& link) {
  fi::FileInfoData file;
  const QString name = owl::library::database::sources::nameOf(link);
  if (!name.isEmpty()) file.name = name.toStdString();
  const QString extension = QFileInfo(name).suffix().toLower();
  if (!extension.isEmpty()) file.extension = extension.toStdString();
  file.origin = link.toString(QUrl::FullyEncoded).toStdString();
  return file;
}

}  // namespace

InfoReader::InfoReader(QObject* parent) : QObject(parent) {
  // AppTranslator's LanguageChange comes to the application object.
  QCoreApplication::instance()->installEventFilter(this);
}

void InfoReader::setSource(const QUrl& source) {
  if (source == source_) return;
  source_ = source;
  emit sourceChanged();
  refresh();
}

/**
 * Each read has its number: only the latest one's answer is published. The
 * worker holds the reader only by a QPointer, which it never follows: the
 * answer is posted to the application object, on the GUI thread, and that
 * follows it there, so a reader deleted meanwhile is simply not answered
 * and its destructor never waits for a slow link.
 */
void InfoReader::refresh() {
  const int generation = ++generation_;
  // The window closed, or shows another file: this one's thread ends, and
  // a slow link under way there doesn't hold the next read.
  thread_.close();
  if (source_.isEmpty()) {
    read_ = {};
    word();
    setBusy(false);
    return;
  }
  setBusy(true);
  thread_.post(
      [self = QPointer<InfoReader>(this), source = source_, generation] {
        const owl::async::Busy busy("read a file's info", kReadLimit);
        Read answer = read(source);
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [self, generation, answer = std::move(answer)]() mutable {
              if (self) self->publish(generation, std::move(answer));
            },
            Qt::QueuedConnection);
      });
}

/**
 * A local file: what its file system says, and FFmpeg's reading of it. A
 * link: FFmpeg's reading only (up to its 10 s timeout, which busy shows).
 * FFmpeg's is kept only when the kind needs it: a picture's page is
 * Exiv2's, and a text file's "stream" is FFmpeg's guess.
 */
InfoReader::Read InfoReader::read(const QUrl& source) {
  Read answer;
  std::string location;
  if (source.isLocalFile()) {
    // The path's bytes as the file system has them (UTF-8 on Android).
    location = QFile::encodeName(source.toLocalFile()).toStdString();
    std::optional<fi::FileInfoData> file = fi::readFile(location);
    // A file that isn't there has nothing to show but that.
    if (!file) {
      answer.missing = true;
      return answer;
    }
    answer.file = std::move(*file);
    // The post's tags the download or the import wrote into it, then
    // those the app keeps for it.
    answer.tags = fi::readTags(location);
    addKeptTags(answer.tags, source.toLocalFile());
  } else if (isWebLink(source)) {
    location = source.toString(QUrl::FullyEncoded).toStdString();
    answer.file = linkFile(source);
  } else {
    // A content:// document: neither std::filesystem nor FFmpeg opens it
    // by its URI; it needs Android's file descriptor (TODO.md). Its name
    // and its address meanwhile.
    answer.file = linkFile(source);
    return answer;
  }
  // The window closed meanwhile: nobody waits for the slow part.
  if (owl::async::asked_to_die()) return answer;
  std::optional<fi::video::VideoInfoData> probed = fi::video::probe(location);
  answer.kind = fi::classify(location, probed);
  // Exiv2's part: a picture's camera and place, and what a phone or a camera
  // writes in a video (the user, 2026-12-24). None for a link.
  if (answer.kind == fi::Kind::kVideo || answer.kind == fi::Kind::kAudio) {
    answer.shot = fi::video::shotOf(*probed, fi::image::probe(location));
    answer.video = std::move(probed);
  } else if (answer.kind == fi::Kind::kImage) {
    answer.shot = fi::image::probe(location);
  }
  return answer;
}

void InfoReader::publish(int generation, Read read) {
  // A newer read is under way: this answer is for a source gone by.
  if (generation != generation_) return;
  read_ = std::move(read);
  word();
  setBusy(false);
}

/**
 * Words what was read, in the app's language: a video's or an audio's
 * page from FFmpeg's reading and the tags it carries, any other a file's.
 * An audio goes through the video's model until it has its own: its page
 * has Tracks and Container, no Video. The post's tags the file keeps are
 * the Tags section of any of them (a picture's too), and the post's page
 * where it came from; they go into copies, since a language change words
 * the same reading again.
 */
void InfoReader::word() {
  fi::FileInfoData file = read_.file;
  fi::MediaInfoData media = read_.video  ? fi::video::mediaInfoOf(*read_.video)
                            : read_.shot ? read_.shot->media
                                         : fi::MediaInfoData{};
  if (read_.tags) fi::addTags(*read_.tags, file, media);
  if (read_.video) {
    page_ = pageOf(file, media, *read_.video,
                   read_.shot.value_or(fi::image::ImageInfoData{}));
  } else if (read_.shot) {
    page_ = pageOf(file, media, *read_.shot);
  } else if (!media.tags.empty()) {
    page_ = pageOf(file, media);
  } else {
    page_ = pageOf(file);
  }
  // Nothing read (no source, a file gone): no extra either.
  if (alone_ || !page_.sections.isEmpty()) {
    for (qsizetype i = 0; i < extra_.size(); ++i) {
      const owl::presentation::ui::InfoSection& extra = extra_.at(i);
      if (extra.rows.isEmpty()) continue;
      page_.sections.append({.section = kExtraSection + static_cast<int>(i),
                             .title = extra.title,
                             // A folded one's rows are a list: how many.
                             .peek = extra.folded && extra.rows.size() > 1
                                         ? QString::number(extra.rows.size())
                                         : extra.rows.front().value,
                             .open = alone_ && !extra.folded,
                             .rows = extra.rows,
                             .chips = {}});
    }
  }
  kind_ = readerKind(read_.kind);
  emit pageChanged();
}

QString InfoReader::text() const { return textOf(page_); }

QString InfoReader::searchText(const QStringList& tags) const {
  return owl::library::search::textForTags(tags);
}

void InfoReader::setExtra(
    const QList<owl::presentation::ui::InfoSection>& extra) {
  if (extra == extra_) return;
  extra_ = extra;
  emit extraChanged();
  word();
}

void InfoReader::setAlone(bool alone) {
  if (alone == alone_) return;
  alone_ = alone;
  emit aloneChanged();
  word();
}

void InfoReader::setBusy(bool busy) {
  if (busy == busy_) return;
  busy_ = busy;
  emit busyChanged();
}

bool InfoReader::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::LanguageChange) word();
  return QObject::eventFilter(watched, event);
}

}  // namespace owl::media::info

#include "moc_inforeader.cpp"  // IWYU pragma: keep
