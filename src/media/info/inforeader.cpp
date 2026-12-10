// SPDX-License-Identifier: BSD-3-Clause

#include "inforeader.h"

#include <stl/fileinfo/classify.h>
#include <stl/fileinfo/tags.h>
#include <stl/fileinfo/video/videoinfowindowmodel.h>

#include <QCoreApplication>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QThreadPool>
#include <string>
#include <utility>

#include "infowriter.h"
#include "mediaentry.h"

// In the OwlView every file is read with FFmpeg, TagLib and Exiv2 (the
// user, 2026-12-08): one switched off would make its fields vanish, and a
// file would look like one without them. cmake/owlstl.cmake stops the
// configure first; this stops a build that got here otherwise.
static_assert(OWL_STL_FFMPEG && OWL_STL_TAGLIB && OWL_STL_EXIV2,
              "the OwlView reads every file with FFmpeg, TagLib and Exiv2: "
              "configure with OWL_STL_FFMPEG, OWL_STL_TAGLIB and OWL_STL_EXIV2 "
              "ON (cmake/owlstl.cmake)");

namespace owl::media::info {

namespace {

namespace fi = stl::fileinfo;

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

/** Where the extra sections' numbers start: after stl::fileinfo's. */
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
  if (source_.isEmpty()) {
    read_ = {};
    word();
    setBusy(false);
    return;
  }
  setBusy(true);
  QThreadPool::globalInstance()->start(
      [self = QPointer<InfoReader>(this), source = source_, generation] {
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
 * The reading is kept only when the kind needs it: a picture's page has
 * no model of its own yet, and a text file's "stream" is FFmpeg's guess.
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
    // The post's tags the download or the import wrote into it.
    answer.tags = fi::readTags(location);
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
  std::optional<fi::video::VideoInfoData> probed = fi::video::probe(location);
  answer.kind = fi::classify(location, probed);
  if (answer.kind == fi::Kind::kVideo || answer.kind == fi::Kind::kAudio) {
    answer.video = std::move(probed);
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
  fi::MediaInfoData media =
      read_.video ? fi::video::mediaInfoOf(*read_.video) : fi::MediaInfoData{};
  if (read_.tags) fi::addTags(*read_.tags, file, media);
  if (read_.video) {
    page_ = pageOf(file, media, *read_.video);
  } else if (!media.tags.empty()) {
    page_ = pageOf(file, media);
  } else {
    page_ = pageOf(file);
  }
  // Nothing read (no source, a file gone): no extra either.
  if (!page_.sections.isEmpty()) {
    for (qsizetype i = 0; i < extra_.size(); ++i) {
      const owl::presentation::ui::InfoSection& extra = extra_.at(i);
      if (extra.rows.isEmpty()) continue;
      page_.sections.append({.section = kExtraSection + static_cast<int>(i),
                             .title = extra.title,
                             .peek = extra.rows.front().value,
                             .open = false,
                             .rows = extra.rows,
                             .chips = {}});
    }
  }
  kind_ = readerKind(read_.kind);
  emit pageChanged();
}

QString InfoReader::text() const { return textOf(page_); }

void InfoReader::setExtra(
    const QList<owl::presentation::ui::InfoSection>& extra) {
  if (extra == extra_) return;
  extra_ = extra;
  emit extraChanged();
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
