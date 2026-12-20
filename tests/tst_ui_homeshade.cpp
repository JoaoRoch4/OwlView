// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QList>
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
    "import Ui\n"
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
};

/** Whether below is painted before above: siblings, by z, then by order. */
bool paintedUnder(const QQuickItem* below, const QQuickItem* above) {
  if (below->parentItem() != above->parentItem()) return false;
  if (below->z() != above->z()) return below->z() < above->z();
  const QList<QQuickItem*> order = below->parentItem()->childItems();
  return order.indexOf(below) < order.indexOf(above);
}

}  // namespace

// The lamp's depth on the Home (the user, 2026-12-20: "o efeito de
// iluminação tá escurecendo as thumbnails ... a thumbnail não pode ter
// efeito de iluminação"): the shade deepens the ground, under the list,
// never over its tiles and their pictures.
class TestUiHomeShade : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  void theShadeLiesUnderTheList() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* shade = scene.ui.find(QStringLiteral("homeDepthShade"));
    QQuickItem* list = scene.ui.find(QStringLiteral("homeList"));
    QVERIFY(shade);
    QVERIFY(list);
    QVERIFY(shade->isVisible());
    QVERIFY(paintedUnder(shade, list));
  }
};

QTEST_MAIN(TestUiHomeShade)
#include "tst_ui_homeshade.moc"
