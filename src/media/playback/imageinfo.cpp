// SPDX-License-Identifier: BSD-3-Clause

#include "imageinfo.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QImageIOHandler>
#include <QImageReader>
#include <QLocale>
#include <QSize>

#include "mediaentry.h"

namespace owl::media::playback {

namespace {

QString text(const char* source) {
  return QCoreApplication::translate("ImageInfo", source);
}

/** folder as the file browser names it: "Storage/Pictures/…" under storage. */
QString folderName(const QString& folder, const QString& storage) {
  const QString root = QDir::cleanPath(storage);
  if (!storage.isEmpty() &&
      (folder == root || folder.startsWith(root + QLatin1Char('/')))) {
    return text("Storage") + folder.mid(root.size());
  }
  return folder;
}

}  // namespace

QList<owl::presentation::ui::InfoSection> imageSections(
    const QUrl& image, bool animated, const QString& storage) {
  const QString path =
      image.isLocalFile() ? image.toLocalFile() : image.toString();
  QImageReader reader(path);
  const QFileInfo info(path);

  QList<owl::presentation::ui::InfoRow> file{
      {text("Name"), owl::library::database::sources::nameOf(image)}};
  const QByteArray format = reader.format();
  if (!format.isEmpty()) {
    file.append({text("Format"), QString::fromLatin1(format).toUpper()});
  }
  if (info.size() > 0) {
    file.append({text("Size"), QLocale().formattedDataSize(info.size())});
  }
  if (image.isLocalFile()) {
    file.append({text("Folder"), folderName(info.absolutePath(), storage)});
  }

  QList<owl::presentation::ui::InfoRow> picture;
  const QImageIOHandler::Transformations turned = reader.transformation();
  QSize size = reader.size();
  if (turned & QImageIOHandler::TransformationRotate90) size.transpose();
  if (!size.isEmpty()) {
    picture.append(
        {text("Resolution"),
         QStringLiteral("%1 × %2").arg(size.width()).arg(size.height())});
  }
  picture.append(
      {text("Orientation"), turned == QImageIOHandler::TransformationNone
                                ? text("Normal")
                                : text("As taken (EXIF)")});
  picture.append({text("Animated"), animated ? text("Yes") : text("No")});

  return {{text("File"), file}, {text("Picture"), picture}};
}

bool isLongImage(const QSize& shown) {
  constexpr int kLongRatio = 2;  // Height over width.
  return !shown.isEmpty() && shown.height() >= kLongRatio * shown.width();
}

}  // namespace owl::media::playback
