// SPDX-License-Identifier: BSD-3-Clause

#ifndef IMAGEINFO_H
#define IMAGEINFO_H

#include <QList>
#include <QString>
#include <QUrl>

#include "inforows.h"

// The info card's sections for a picture on show (README §6), as MediaInfo's,
// already worded: File (name, format, size, and the folder as "Storage/…"
// when it is under storage) and Picture (the resolution as shown, EXIF
// rotation applied; the orientation; whether it moves). From the file's
// header (QImageReader): nothing is decoded.
QList<InfoSection> imageSections(const QUrl& image, bool animated,
                                 const QString& storage);

#endif  // IMAGEINFO_H
