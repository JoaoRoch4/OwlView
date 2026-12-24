// SPDX-License-Identifier: BSD-3-Clause

#ifndef INFOREADER_H
#define INFOREADER_H

#include <owl/fileinfo/file.h>
#include <owl/fileinfo/image/imageinfo.h>
#include <owl/fileinfo/tags.h>
#include <owl/fileinfo/video/videoinfo.h>
#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <optional>

#include "infopage.h"
#include "inforows.h"
#include "modalthread.h"

namespace owl::media::info {

/**
 * The one info window's reader: given a file's URL, it reads what the file
 * holds off the GUI thread and gives the window its page. A worker of the
 * global thread pool reads (owl-stl: the file system, FFmpeg's probe, the
 * kind by the content); the GUI thread words it (pageOf()), and words it
 * again when the app's language changes, without reading again. A newer
 * source makes a late answer stale, and it is dropped; a reader gone before
 * its answer drops it too, without waiting for the worker.
 *
 * The sources: a local file, and an http(s) link (FFmpeg only: its name
 * and the link as its origin). A content:// document is not read yet: its
 * page has its name and its address only (TODO.md).
 */
class InfoReader : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)
  Q_PROPERTY(owl::media::info::InfoPage page READ page NOTIFY pageChanged FINAL)
  Q_PROPERTY(owl::media::info::InfoReader::Kind kind READ kind NOTIFY
                 pageChanged FINAL)
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged FINAL)
  Q_PROPERTY(bool missing READ missing NOTIFY pageChanged FINAL)
  Q_PROPERTY(QList<owl::presentation::ui::InfoSection> extra READ extra WRITE
                 setExtra NOTIFY extraChanged FINAL)
  Q_PROPERTY(bool alone READ alone WRITE setAlone NOTIFY aloneChanged FINAL)

 public:
  /** What the file is, by its content (owl::fileinfo::classify()). */
  enum class Kind {
    File,  /**< Not media, or nothing read. */
    Video, /**< A video stream. */
    Audio, /**< Audio tracks alone, a cover or not. */
    Image, /**< A picture, animated too. */
  };
  Q_ENUM(Kind)

  explicit InfoReader(QObject* parent = nullptr);

  QUrl source() const { return source_; }
  /** A new source is read at once. */
  void setSource(const QUrl& source);
  InfoPage page() const { return page_; }
  Kind kind() const { return kind_; }
  /** A worker is reading the source. */
  bool busy() const { return busy_; }
  /** The source is a local file that isn't there. */
  bool missing() const { return read_.missing; }
  /**
   * Sections from outside the file, last on the page: how the player plays
   * it (MediaInfo: the decoders, the rendering, the app's version).
   */
  QList<owl::presentation::ui::InfoSection> extra() const { return extra_; }
  void setExtra(const QList<owl::presentation::ui::InfoSection>& extra);

  /**
   * The extra sections are the whole page, with no file to read: the app's
   * technical info (AppInfo), open but for the folded ones.
   */
  bool alone() const { return alone_; }
  void setAlone(bool alone);

  /** Reads the source again: the file changed. */
  Q_INVOKABLE void refresh();
  /** The page as text, for "Copy all" (textOf()). */
  Q_INVOKABLE QString text() const;
  /** What the search bar gets for tags of the page (textForTags). */
  Q_INVOKABLE QString searchText(const QStringList& tags) const;

 signals:
  void sourceChanged();
  void pageChanged();
  void busyChanged();
  void extraChanged();
  void aloneChanged();

 protected:
  /** The app's LanguageChange: the page in the new language. */
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  /** What a worker read of a source, before any word: owl-stl's data. */
  struct Read {
    owl::fileinfo::FileInfoData file;
    /** FFmpeg's reading, kept only for a video or an audio. */
    std::optional<owl::fileinfo::video::VideoInfoData> video;
    /** A picture's own words, by Exiv2; a video's shot, by both. */
    std::optional<owl::fileinfo::image::ImageInfoData> shot;
    owl::fileinfo::Kind kind = owl::fileinfo::Kind::kFile;
    bool missing = false; /**< A local file that isn't there. */
    /** The tags and the post a local file keeps (readTags()). */
    std::optional<owl::fileinfo::TagData> tags;
  };

  /** Reads source; on a worker, so it touches nothing of the reader's. */
  static Read read(const QUrl& source);
  /** The worker's answer, on the GUI thread, unless a newer one is due. */
  void publish(int generation, Read read);
  /** page_ and kind_ from read_, in the app's language. */
  void word();
  void setBusy(bool busy);

  QUrl source_;
  owl::core::ModalThread thread_{"info"}; /**< While there is a source. */
  Read read_;
  QList<owl::presentation::ui::InfoSection> extra_;
  InfoPage page_;
  Kind kind_ = Kind::File;
  bool alone_ = false;
  bool busy_ = false;
  int generation_ = 0; /**< The latest read's; an older answer is stale. */
};

}  // namespace owl::media::info

#endif  // INFOREADER_H
