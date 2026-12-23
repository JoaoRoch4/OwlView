// SPDX-License-Identifier: BSD-3-Clause

#ifndef FOLDERICONS_H
#define FOLDERICONS_H

#include <qqmlregistration.h>

#include <QObject>
#include <QString>

namespace owl::media::formats {

/**
 * Which icon stands for a folder in the lists, by its name (the user,
 * 2026-12-23: "cada pasta você pega um SVG que representa ela … DCMI você
 * pega uma câmera, galeria … uma montanha, aí vídeos … um filme"). The
 * folders Android and the usual apps make, in English and Portuguese.
 */
class FolderIcons : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  /**
   * The icon's name under qml/ui/icons, without ".svg": "folders/camera". A
   * name that says nothing has the plain folder, open or closed.
   */
  Q_INVOKABLE static QString nameOf(const QString& folder, bool opened);
};

}  // namespace owl::media::formats

#endif  // FOLDERICONS_H
