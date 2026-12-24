// SPDX-License-Identifier: BSD-3-Clause

#ifndef FILEICONS_H
#define FILEICONS_H

#include <qqmlregistration.h>

#include <QObject>
#include <QString>

#include "mediakind.h"

namespace owl::media::formats {

/**
 * Which of qml/ui/icons/types/ stands for a file while it has no picture, in
 * the drawers' lists (the user, 2026-12-23, with SVG Repo's file types:
 * "Deixa transparente e no estilo"). By its extension, else by its kind.
 */
class FileIcons : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  /**
   * The icon's name, without ".svg". kind as the lists show it; None where
   * only the extension is known (a download).
   */
  Q_INVOKABLE static QString nameOf(const QString& extension,
                                    owl::media::formats::ItemKind::Kind kind);
  /**
   * The small icon over a file's thumbnail that says what it is
   * (qml/ui/icons/kinds/, the user, 2026-12-24: "Coloca só um SVG de vídeo,
   * ou representando uma imagem, ou o SVG de GIF só"): `video`, `image` or
   * `gif`; empty for the rest, music and links among them.
   */
  Q_INVOKABLE static QString kindOf(const QString& extension,
                                    owl::media::formats::ItemKind::Kind kind);
};

}  // namespace owl::media::formats

#endif  // FILEICONS_H
