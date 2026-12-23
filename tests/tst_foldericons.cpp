// SPDX-License-Identifier: BSD-3-Clause

#include <QString>
#include <QTest>

#include "foldericons.h"

using owl::media::formats::FolderIcons;

// Which icon stands for a folder (the user, 2026-12-23: "cada pasta você
// pega um SVG que representa ela").
class TestFolderIcons : public QObject {
  Q_OBJECT

 private slots:
  void byTheNamesWords_data() {
    QTest::addColumn<QString>("folder");
    QTest::addColumn<QString>("icon");
    const auto row = [](const char* folder, const char* icon) {
      QTest::newRow(folder)
          << QString::fromUtf8(folder)
          << QStringLiteral("folders/") + QString::fromLatin1(icon);
    };
    // The user's own examples.
    row("DCIM", "camera");
    row("Galeria", "image");
    row("Vídeos", "film-strip");
    // Android's.
    row("Camera", "camera");
    row("Pictures", "image");
    row("Movies", "film-strip");
    row("Music", "music-notes");
    row("Download", "download-simple");
    row("Screenshots", "device-mobile-camera");
    row("Documents", "file-text");
    // Accents, capitals and what separates the words don't matter.
    row("MÚSICAS", "music-notes");
    row("Capturas de tela", "device-mobile-camera");
    row("minhas_fotos-2026", "image");
    // What the files are, before the app they came from.
    row("WhatsApp Video", "film-strip");
    row("WhatsApp Images", "image");
    row("WhatsApp", "whatsapp-logo");
  }

  void byTheNamesWords() {
    QFETCH(QString, folder);
    QFETCH(QString, icon);
    QCOMPARE(FolderIcons::nameOf(folder, false), icon);
    // Open, it is the same: the tint says it.
    QCOMPARE(FolderIcons::nameOf(folder, true), icon);
  }

  // Only whole words count: "Cameraman" is no camera, "Partes" no art.
  void anotherNameIsAPlainFolder() {
    for (const char* folder : {"Fractais", "Cameraman", "Partes", "2026", ""}) {
      const QString name = QString::fromLatin1(folder);
      QCOMPARE(FolderIcons::nameOf(name, false),
               QStringLiteral("folder_closed"));
      QCOMPARE(FolderIcons::nameOf(name, true), QStringLiteral("folder_open"));
    }
  }
};

QTEST_GUILESS_MAIN(TestFolderIcons)
#include "tst_foldericons.moc"
