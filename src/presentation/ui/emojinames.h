// SPDX-License-Identifier: BSD-3-Clause

#ifndef EMOJINAMES_H
#define EMOJINAMES_H

#include <qqmlregistration.h>

#include <QObject>
#include <QString>
#include <QUrl>

namespace owl::presentation::ui {

/**
 * Emoji in place of a name, to show the screen without saying what the files
 * are (`blur on`; the user, 2026-12-26: "borra os nomes dos arquivos também
 * subistitui por emojis"). As much of a line as the name takes, and a media
 * file's extension after them, as it is ("faz a string de emojis ter o mesmo
 * tamanho do título e a extensão aparecer"). The same name always gets the
 * same ones, so a file can still be followed from one screen to another; the
 * name can't be read back from them. An empty name stays empty.
 */
QString emojiName(const QString& name);

/** The same for QML (FileNames.qml, which asks only while they are hidden). */
class EmojiNames : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  Q_INVOKABLE static QString of(const QString& name);
  /** text with emoji in place of source's file name: its folders stay. */
  Q_INVOKABLE static QString inPath(const QString& text, const QUrl& source);
};

}  // namespace owl::presentation::ui

#endif  // EMOJINAMES_H
