// SPDX-License-Identifier: BSD-3-Clause

#include <QMetaObject>
#include <QQuickItem>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "foldericons.h"
#include "preferences.h"
#include "uiharness.h"

namespace {

constexpr int kReady = 1;  // Image.Ready

/** One name for each icon of qml/ui/icons/folders, and a plain folder. */
constexpr const char* kFolders[] = {"DCIM",
                                    "Pictures",
                                    "Movies",
                                    "Music",
                                    "Download",
                                    "Screenshots",
                                    "Screen recordings",
                                    "Documents",
                                    "Webtoon",
                                    "Recordings",
                                    "Notifications",
                                    "Alarms",
                                    "Ringtones",
                                    "Podcasts",
                                    "GIFs",
                                    "Stickers",
                                    "Favoritos",
                                    "Natureza",
                                    "Family",
                                    "Viagem",
                                    "Games",
                                    "Art",
                                    "Lixeira",
                                    "Backup",
                                    "Android",
                                    "WhatsApp",
                                    "Telegram",
                                    "Instagram",
                                    "Facebook",
                                    "Messenger",
                                    "Twitter",
                                    "TikTok",
                                    "YouTube",
                                    "Reddit",
                                    "Discord",
                                    "Pinterest",
                                    "Bluetooth",
                                    "Fractais"};

}  // namespace

// The drawers' folder rows show the icon their name asks for (the user,
// 2026-12-23), and every one of them is in the module.
class TestUiFolderIcons : public QObject {
  Q_OBJECT

 private slots:
  void everyFolderIconLoads() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* row = ui.load(QStringLiteral("Ui"), QStringLiteral("FolderRow"),
                              {{QStringLiteral("label"), QString()}});
    QVERIFY(row);
    QQuickItem* icon = ui.find(QStringLiteral("folderIcon"));
    QVERIFY(icon);
    QQuickItem* image = icon->childItems().value(0);
    QVERIFY(image);
    for (const char* folder : kFolders) {
      const QString name = QString::fromLatin1(folder);
      row->setProperty("label", name);
      const QString file =
          owl::media::formats::FolderIcons::nameOf(name, false);
      QVERIFY2(image->property("source").toUrl().toString().endsWith(
                   QStringLiteral("icons/") + file + QStringLiteral(".svg")),
               folder);
      QTRY_VERIFY2(image->property("status").toInt() == kReady, folder);
    }
    // The last one, plain, opens.
    row->setProperty("opened", true);
    QVERIFY(image->property("source").toUrl().toString().endsWith(
        QStringLiteral("icons/folder_open.svg")));
    QTRY_COMPARE(image->property("status").toInt(), kReady);
  }
};

QTEST_MAIN(TestUiFolderIcons)
#include "tst_ui_foldericons.moc"
