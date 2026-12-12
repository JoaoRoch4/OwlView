// SPDX-License-Identifier: BSD-3-Clause

#ifndef INFOPAGE_H
#define INFOPAGE_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include "inforows.h"

namespace owl::media::info {

// The one info window's content, already worded (pageOf(), infowriter.h), as
// QML value types: the window only lays it out.

/**
 * A section of the info window: Video, Color and HDR, Tracks, the File...
 * It has rows or chips (the tags), never neither: a section without any of
 * the file's fields is not there.
 */
struct InfoPageSection {
  Q_GADGET
  QML_VALUE_TYPE(infoPageSection)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(int section MEMBER section FINAL)
  Q_PROPERTY(QString title MEMBER title FINAL)
  Q_PROPERTY(QString peek MEMBER peek FINAL)
  Q_PROPERTY(bool open MEMBER open FINAL)
  Q_PROPERTY(QList<owl::presentation::ui::InfoRow> rows MEMBER rows FINAL)
  Q_PROPERTY(QStringList chips MEMBER chips FINAL)

 public:
  /** Which one: a owl::fileinfo::Section, the same for every file. */
  int section = 0;
  QString title;
  /** The one line it shows closed: "HEVC · 4K", "2 audio · 1 subtitle". */
  QString peek;
  /** Whether it shows its rows; the window starts with this. */
  bool open = false;
  QList<owl::presentation::ui::InfoRow> rows;
  /** The tags, each a chip. */
  QStringList chips;

  friend bool operator==(const InfoPageSection&,
                         const InfoPageSection&) = default;
};

/**
 * What the info window shows of one file: the header (title, a line of the
 * main facts, the format chips) and the sections, in order.
 */
struct InfoPage {
  Q_GADGET
  QML_VALUE_TYPE(infoPage)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QString title MEMBER title FINAL)
  Q_PROPERTY(QString subtitle MEMBER subtitle FINAL)
  Q_PROPERTY(QString facts MEMBER facts FINAL)
  Q_PROPERTY(QStringList chips MEMBER chips FINAL)
  Q_PROPERTY(
      QList<owl::media::info::InfoPageSection> sections MEMBER sections FINAL)

 public:
  QString title;
  /** The movie's or the episode's subtitle, when the file has one. */
  QString subtitle;
  /** Duration, resolution, frame rate and size: "02:31 · 3840 × 2160". */
  QString facts;
  /** The extension and the main formats: MKV, HDR10, HEVC. */
  QStringList chips;
  QList<InfoPageSection> sections;

  friend bool operator==(const InfoPage&, const InfoPage&) = default;
};

}  // namespace owl::media::info

#endif  // INFOPAGE_H
