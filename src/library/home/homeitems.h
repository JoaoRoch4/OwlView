// SPDX-License-Identifier: BSD-3-Clause

#ifndef HOMEITEMS_H
#define HOMEITEMS_H

#include <qqmlregistration.h>

#include <QObject>
#include <QString>
#include <QUrl>

#include "longpicture.h"
#include "mediakind.h"

namespace owl::library::home {

/**
 * A medium on the home screen, as QML reads it (homeItem), already worded:
 * chip is the length, empty with none (until 2026-12-23 the file type,
 * which only the icon of a file with no picture says now); resolution is a
 * video's, as people say it (1080p), empty while unknown; progress is 0–1, or
 * -1 with no position; kind is ItemKind's Video, Audio, Image or Link.
 */
struct HomeItem {
  Q_GADGET
  QML_VALUE_TYPE(homeItem)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QUrl source MEMBER source FINAL)
  Q_PROPERTY(QString name MEMBER name FINAL)
  Q_PROPERTY(QString subtitle MEMBER subtitle FINAL)
  Q_PROPERTY(QUrl thumbnail MEMBER thumbnail FINAL)
  Q_PROPERTY(double aspect MEMBER aspect FINAL)
  Q_PROPERTY(qint64 durationMs MEMBER duration_ms FINAL)
  Q_PROPERTY(double progress MEMBER progress FINAL)
  Q_PROPERTY(bool isNew MEMBER is_new FINAL)
  Q_PROPERTY(owl::media::formats::ItemKind::Kind kind MEMBER kind FINAL)
  Q_PROPERTY(QString ext MEMBER ext FINAL)
  Q_PROPERTY(QString chip MEMBER chip FINAL)
  Q_PROPERTY(QString resolution MEMBER resolution FINAL)
  /** A picture twice as tall as wide or more (a comic's strip): the masonry
   * shows its file in strips at the tile's width, not its thumbnail. */
  Q_PROPERTY(bool longPicture READ longPicture FINAL)

 public:
  QUrl source;
  QString name;
  QString subtitle;
  QUrl thumbnail;
  double aspect = 0;
  qint64 duration_ms = -1;
  double progress = -1;
  bool is_new = false;
  owl::media::formats::ItemKind::Kind kind =
      owl::media::formats::ItemKind::None;
  QString ext;
  QString chip;
  QString resolution;

  /** Whether it is a long picture (owl::media::playback::isLongAspect). */
  [[nodiscard]] bool longPicture() const {
    return kind == owl::media::formats::ItemKind::Image &&
           owl::media::playback::isLongAspect(aspect);
  }

  friend bool operator==(const HomeItem&, const HomeItem&) = default;
};

/**
 * A folder holding media, as QML reads it (homeFolder): summary is "12 files
 * · 1.4 GB"; isNew when it has a file from the last 7 days with no position.
 * No url: none (a value type can't be null).
 */
struct HomeFolder {
  Q_GADGET
  QML_VALUE_TYPE(homeFolder)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QUrl url MEMBER url FINAL)
  Q_PROPERTY(QString name MEMBER name FINAL)
  Q_PROPERTY(int count MEMBER count FINAL)
  Q_PROPERTY(qint64 sizeBytes MEMBER size_bytes FINAL)
  Q_PROPERTY(QString summary MEMBER summary FINAL)
  Q_PROPERTY(bool isNew MEMBER is_new FINAL)

 public:
  QUrl url;
  QString name;
  int count = 0;
  qint64 size_bytes = 0;
  QString summary;
  bool is_new = false;

  friend bool operator==(const HomeFolder&, const HomeFolder&) = default;
};

}  // namespace owl::library::home

#endif  // HOMEITEMS_H
