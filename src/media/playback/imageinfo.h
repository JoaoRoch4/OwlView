// SPDX-License-Identifier: BSD-3-Clause

#ifndef IMAGEINFO_H
#define IMAGEINFO_H

#include <QList>
#include <QSize>
#include <QString>
#include <QUrl>

#include "inforows.h"

namespace owl::media::playback {

/**
 * The info card's sections for a picture on show (README §6), as MediaInfo's,
 * already worded: File (name, format, size, and the folder as "Storage/…"
 * when it is under storage) and Picture (the resolution as shown, EXIF
 * rotation applied; the orientation; whether it moves). From the file's
 * header (QImageReader): nothing is decoded.
 */
QList<owl::presentation::ui::InfoSection> imageSections(const QUrl& image,
                                                        bool animated,
                                                        const QString& storage);

/**
 * A picture much taller than wide, as shown (EXIF rotation applied): a
 * webtoon's strip, a long screenshot. Twice as tall as wide or more; the
 * player shows it at the screen's width, in full screen, to scroll down.
 */
bool isLongImage(const QSize& shown);

}  // namespace owl::media::playback

#endif  // IMAGEINFO_H
