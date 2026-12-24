// SPDX-License-Identifier: BSD-3-Clause
// The square in a thumbnail's corner and the bar of what to do with the files
// ticked (the user, 2026-12-24), as the finger uses them.

#include <QByteArray>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>

#include "fileactions_stub.h"
#include "preferences.h"
#include "selection.h"
#include "thumbservice.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT class.

namespace {

// A tile of the home screen, one of its lines and one of the file browser's,
// with the bar at the foot, as UiMain has them.
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    id: root\n"
    "    width: 360\n"
    "    height: 802\n"
    "    property string opened\n"
    "    HomeTile {\n"
    "        objectName: \"tile\"\n"
    "        width: 170\n"
    "        item: ({ name: \"a.jpg\", source: \"file:///m/a.jpg\" })\n"
    "        onTapped: root.opened += \"a \"\n"
    "    }\n"
    "    HomeLine {\n"
    "        objectName: \"line\"\n"
    "        y: 200\n"
    "        width: 340\n"
    "        item: ({ name: \"b.jpg\", source: \"file:///m/b.jpg\" })\n"
    "        onTapped: root.opened += \"b \"\n"
    "    }\n"
    "    MediaTile {\n"
    "        objectName: \"browserTile\"\n"
    "        y: 300\n"
    "        width: 170\n"
    "        height: 120\n"
    "        pickable: true\n"
    "        mediaSource: \"file:///m/c.jpg\"\n"
    "        onTapped: root.opened += \"c \"\n"
    "    }\n"
    "    SelectionBar {\n"
    "        objectName: \"selectionBar\"\n"
    "        anchors.bottom: parent.bottom\n"
    "        width: 360\n"
    "        fileActions: FileActions { objectName: \"files\" }\n"
    "        onAllAsked: Selection.add([\"file:///m/a.jpg\", "
    "\"file:///m/b.jpg\",\n"
    "                                   \"file:///m/c.jpg\", "
    "\"file:///m/d.jpg\"])\n"
    "    }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};
  owl::media::thumbs::ThumbService thumbs;
  UiHarness ui;  // Last: its items go first.
  QQuickItem* root = nullptr;

  bool open() {
    root = ui.loadInline(kScene, {});
    return root != nullptr;
  }
  owl::storage::Selection* selection() {
    return qmlEngine(root)->singletonInstance<owl::storage::Selection*>(
        "io.qt.filenameprovider", "Selection");
  }
  QQuickItem* item(const char* name) const {
    return ui.find(QString::fromLatin1(name));
  }
  // The middle of the square in name's corner.
  void tick(const char* name) {
    QQuickItem* tile = item(name);
    QVERIFY(tile);
    auto* box = tile->findChild<QQuickItem*>(QStringLiteral("pickBox"));
    QVERIFY(box && box->isVisible());
    ui.tap(box);
  }
  QString opened() const { return root->property("opened").toString(); }
  owl::storage::FileActions* files() const {
    return root->findChild<owl::storage::FileActions*>(QStringLiteral("files"));
  }
};

}  // namespace

class TestUiSelection : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // The square ticks and opens nothing; once one is, a tap anywhere on a
  // tile ticks it; with none left, a tap opens again.
  void theSquareTicks() {
    Scene scene;
    QVERIFY(scene.open());
    const QQuickItem* bar = scene.item("selectionBar");
    QVERIFY(bar && !bar->isVisible());
    scene.ui.tap(scene.item("tile"));
    QTRY_COMPARE(scene.opened(), QStringLiteral("a "));
    scene.tick("tile");
    QTRY_COMPARE(scene.selection()->count(), 1);
    QTRY_VERIFY(bar->isVisible());
    scene.tick("line");
    QTRY_COMPARE(scene.selection()->count(), 2);
    scene.ui.tap(scene.item("browserTile"));
    QTRY_COMPARE(scene.selection()->count(), 3);
    QCOMPARE(scene.item("selectionCount")->property("text").toString(),
             QStringLiteral("3 selected"));
    scene.ui.shot(QStringLiteral("three"));
    QCOMPARE(scene.opened(), QStringLiteral("a "));
    scene.ui.tap(scene.item("tile"));
    QTRY_COMPARE(scene.selection()->count(), 2);
    scene.ui.tap(scene.item("selectionClear"));
    QTRY_VERIFY(!bar->isVisible());
    scene.ui.tap(scene.item("tile"));
    QTRY_COMPARE(scene.opened(), QStringLiteral("a a "));
  }

  // All of the list, then the trash, asked first; none stays ticked.
  void allToTheTrash() {
    Scene scene;
    QVERIFY(scene.open());
    scene.tick("tile");
    QTRY_VERIFY(scene.item("selectionBar")->isVisible());
    scene.ui.tap(scene.item("selectionAll"));
    QTRY_COMPARE(scene.selection()->count(), 4);
    scene.ui.tap(scene.item("selection-trash"));
    QQuickItem* yes = nullptr;
    QTRY_VERIFY((yes = scene.item("selectionConfirmYes")) != nullptr);
    QVERIFY(scene.files()->ran.isEmpty());
    scene.ui.tap(yes);
    QTRY_COMPARE(scene.files()->ran,
                 QStringList{QStringLiteral(
                     "trash file:///m/a.jpg file:///m/b.jpg file:///m/c.jpg "
                     "file:///m/d.jpg")});
    QTRY_VERIFY(!scene.selection()->active());
  }

  // A file ticked, then trashed or renamed by its own menu.
  void theMenuOfOneTells() {
    Scene scene;
    QVERIFY(scene.open());
    scene.tick("tile");
    scene.tick("line");
    QTRY_COMPARE(scene.selection()->count(), 2);
    const QUrl renamed(QStringLiteral("file:///m/z.jpg"));
    emit scene.files()->removed(QUrl(QStringLiteral("file:///m/a.jpg")));
    emit scene.files()->moved(QUrl(QStringLiteral("file:///m/b.jpg")), renamed);
    QCOMPARE(scene.selection()->sources(), QList{renamed});
  }

  void copyKeepsNothingTicked() {
    Scene scene;
    QVERIFY(scene.open());
    scene.tick("line");
    QTRY_VERIFY(scene.item("selectionBar")->isVisible());
    scene.ui.tap(scene.item("selection-copy"));
    QTRY_COMPARE(scene.files()->ran,
                 QStringList{QStringLiteral("copy file:///m/b.jpg")});
    QTRY_VERIFY(!scene.selection()->active());
  }
};

QTEST_MAIN(TestUiSelection)
#include "tst_ui_selection.moc"
