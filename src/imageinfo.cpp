// SPDX-License-Identifier: BSD-3-Clause

#include "imageinfo.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QImageIOHandler>
#include <QImageReader>
#include <QLocale>
#include <QSize>
#include <QVariantMap>

#include "playlistmodel.h"

namespace {

QString text(const char* source) {
  return QCoreApplication::translate("ImageInfo", source);
}

QVariantMap row(const QString& label, const QString& value) {
  return {{QStringLiteral("label"), label}, {QStringLiteral("value"), value}};
}

QVariantMap section(const QString& title, const QVariantList& rows) {
  return {{QStringLiteral("title"), title}, {QStringLiteral("rows"), rows}};
}

// folder as the file browser names it: "Storage/Pictures/…" under storage.
QString folderName(const QString& folder, const QString& storage) {
  const QString root = QDir::cleanPath(storage);
  if (!storage.isEmpty() &&
      (folder == root || folder.startsWith(root + QLatin1Char('/')))) {
    return text("Storage") + folder.mid(root.size());
  }
  return folder;
}

}  // namespace

QVariantList imageSections(const QUrl& image, bool animated,
                           const QString& storage) {
  const QString path =
      image.isLocalFile() ? image.toLocalFile() : image.toString();
  QImageReader reader(path);
  const QFileInfo info(path);

  QVariantList file{row(text("Name"), PlaylistModel::nameOf(image))};
  const QByteArray format = reader.format();
  if (!format.isEmpty()) {
    file.append(row(text("Format"), QString::fromLatin1(format).toUpper()));
  }
  if (info.size() > 0) {
    file.append(row(text("Size"), QLocale().formattedDataSize(info.size())));
  }
  if (image.isLocalFile()) {
    file.append(row(text("Folder"), folderName(info.absolutePath(), storage)));
  }

  QVariantList picture;
  const QImageIOHandler::Transformations turned = reader.transformation();
  QSize size = reader.size();
  if (turned & QImageIOHandler::TransformationRotate90) size.transpose();
  if (!size.isEmpty()) {
    picture.append(
        row(text("Resolution"),
            QStringLiteral("%1 × %2").arg(size.width()).arg(size.height())));
  }
  picture.append(
      row(text("Orientation"), turned == QImageIOHandler::TransformationNone
                                   ? text("Normal")
                                   : text("As taken (EXIF)")));
  picture.append(row(text("Animated"), animated ? text("Yes") : text("No")));

  return {section(text("File"), file), section(text("Picture"), picture)};
}
