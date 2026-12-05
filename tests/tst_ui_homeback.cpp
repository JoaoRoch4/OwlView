// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>

#include "fileactions_stub.h"
#include "homefeed.h"
#include "playlistlibrary.h"
#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The home screen whole, as UiMain holds it.
const QByteArray kScene =
    "import QtQuick\n"
    "import MediaPlayer\n"
    "import io.qt.filenameprovider\n"
    "HomeScreen {\n"
    "    objectName: \"home\"\n"
    "    width: 360\n"
    "    height: 802\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};  // The app's singleton.
  owl::library::home::HomeFeed feed;
  owl::library::playlist::PlaylistLibrary library;
  owl::storage::FileActions actions;
  UiHarness ui;  // After the C++ objects: its items go first.
  QQuickItem* home = nullptr;

  bool open() {
    home = ui.loadInline(
        kScene,
        {{QStringLiteral("feed"), QVariant::fromValue(&feed)},
         {QStringLiteral("library"), QVariant::fromValue(&library)},
         {QStringLiteral("fileActions"), QVariant::fromValue(&actions)}});
    return home != nullptr;
  }
  QString tab() const { return home->property("tab").toString(); }
  bool canGoBack() const { return home->property("canGoBack").toBool(); }
  // Android's Back on the home screen (UiMain passes it on while the home
  // screen shows and nothing is over it): whether it took it.
  bool back() const {
    bool took = false;
    QMetaObject::invokeMethod(home, "back", Q_RETURN_ARG(bool, took));
    return took;
  }
};

}  // namespace

// Back always comes to For you before the app goes (the user's request of
// 2026-11-23: "faz o voltar sempre retornar pra home foryou antes de
// fechar").
class TestUiHomeBack : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // On For you with nothing open, Back lets the app go.
  void forYouLetsTheAppGo() {
    Scene scene;
    QVERIFY(scene.open());
    QCOMPARE(scene.tab(), QStringLiteral("foryou"));
    QVERIFY(!scene.canGoBack());
    QVERIFY(!scene.back());
  }

  // Another tab chosen on the rail: Back comes to For you, and only then
  // lets the app go.
  void anotherTabComesBackToForYou() {
    Scene scene;
    QVERIFY(scene.open());
    for (const char* tab : {"folders", "playlists"}) {
      QQuickItem* icon = scene.ui.find(QStringLiteral("rail_") + tab);
      QVERIFY(icon);
      scene.ui.tap(icon);
      QTRY_COMPARE(scene.tab(), QString::fromLatin1(tab));
      QVERIFY(scene.canGoBack());
      QVERIFY(scene.back());
      QCOMPARE(scene.tab(), QStringLiteral("foryou"));
      QVERIFY(!scene.canGoBack());
      QVERIFY(!scene.back());
    }
  }

  // A folder open in Folders: Back closes it first, then comes to For you.
  void aFolderClosesFirst() {
    Scene scene;
    QVERIFY(scene.open());
    scene.ui.tap(scene.ui.find(QStringLiteral("rail_folders")));
    QTRY_COMPARE(scene.tab(), QStringLiteral("folders"));
    scene.home->setProperty("inFolder", true);
    QVERIFY(scene.back());
    QCOMPARE(scene.tab(), QStringLiteral("folders"));
    QVERIFY(!scene.home->property("inFolder").toBool());
    QVERIFY(scene.back());
    QCOMPARE(scene.tab(), QStringLiteral("foryou"));
    QVERIFY(!scene.back());
  }
};

QTEST_MAIN(TestUiHomeBack)
#include "tst_ui_homeback.moc"
