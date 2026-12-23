// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QLatin1Char>
#include <QList>
#include <QPointF>
#include <QQmlEngine>
#include <QQuickItem>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QVariant>

#include "backstack.h"
#include "fileactions_stub.h"
#include "homefeed.h"
#include "mediadb.h"
#include "mediaindex.h"
#include "medialists.h"
#include "playlistlibrary.h"
#include "positionbook.h"
#include "preferences.h"
#include "tilelayout.h"
#include "uiharness.h"
#include "uisounds.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The home screen with Back's history, wired as UiMain wires them (its
// notePlace(), keepScroll, back() and restore(), Home's part): a tile
// chosen hides Home, as the player coming up does.
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    id: root\n"
    "    required property HomeFeed feed\n"
    "    required property PlaylistLibrary library\n"
    "    required property FileActions fileActions\n"
    "    width: 360\n"
    "    height: 802\n"
    "    function note(): void {\n"
    "        steps.reach(!home.visible, home.tab, home.folderKey,\n"
    "                    home.searching, home.searchText, home.scrollY,\n"
    "                    \"\", \"\")\n"
    "    }\n"
    "    function back(): bool {\n"
    "        if (home.visible) {\n"
    "            if (home.closeRail())\n"
    "                return true\n"
    "            if (steps.atRoot)\n"
    "                return false\n"
    "        }\n"
    "        root.restore(steps.back())\n"
    "        return true\n"
    "    }\n"
    "    function closeVideo(): void {\n"
    "        root.restore(steps.leavePlayer())\n"
    "    }\n"
    "    function restore(place: backPlace): void {\n"
    "        if (place.player) {\n"
    "            home.visible = false\n"
    "            return\n"
    "        }\n"
    "        home.reopen(place)\n"
    "        home.visible = true\n"
    "    }\n"
    "    BackStack {\n"
    "        id: steps\n"
    "        objectName: \"steps\"\n"
    "        onAdvanced: UiSounds.play(UiSounds.Advance)\n"
    "        onWentBack: UiSounds.play(UiSounds.Back)\n"
    "    }\n"
    "    HomeScreen {\n"
    "        id: home\n"
    "        objectName: \"home\"\n"
    "        anchors.fill: parent\n"
    "        feed: root.feed\n"
    "        library: root.library\n"
    "        fileActions: root.fileActions\n"
    "        onPlaceChanged: Qt.callLater(root.note)\n"
    "        onVisibleChanged: Qt.callLater(root.note)\n"
    "        onScrollYChanged: {\n"
    "            if (home.visible)\n"
    "                steps.keepScroll(home.tab, home.folderKey,\n"
    "                                 home.searching, home.scrollY)\n"
    "        }\n"
    "        onMediaChosen: (source) => home.visible = false\n"
    "        Component.onCompleted: Qt.callLater(root.note)\n"
    "    }\n"
    "}\n";

// The home screen over a folder of many pictures, the feed walked once, in
// the masonry (the user's mosaic).
struct Scene {
  owl::core::Preferences prefs{nullptr};  // The app's singleton.
  QTemporaryDir data;
  owl::library::database::MediaDb db{data.path() + QStringLiteral("/media.db")};
  QTemporaryDir dir;
  owl::library::database::MediaIndex index{{dir.path()}};
  owl::library::home::PositionBook positions;
  owl::library::playlist::PlaylistLibrary library;
  owl::library::MediaLists lists;
  owl::library::home::HomeFeed feed;
  owl::storage::FileActions actions;
  UiHarness ui;  // After the C++ objects: its items go first.
  QQuickItem* root = nullptr;
  QQuickItem* home = nullptr;

  bool open(int pictures) {
    for (int n = 0; n < pictures; ++n) {
      QFile file(QFileInfo(dir.path()).absoluteFilePath() + QLatin1Char('/') +
                 QStringLiteral("p%1.png").arg(n, 3, 10, QLatin1Char('0')));
      if (!file.open(QIODevice::WriteOnly) || file.write("x") != 1)
        return false;
    }
    lists.classBegin();
    lists.setLibrary(&library);
    lists.componentComplete();
    feed.setIndex(&index);
    feed.setPositions(&positions);
    feed.setLists(&lists);
    feed.setView(owl::presentation::ui::TileLayout::Masonry);
    feed.refresh();
    if (!feed.scanning() ||
        !QTest::qWaitFor([this] { return !feed.scanning(); }, 10000)) {
      return false;
    }
    root = ui.loadInline(
        kScene,
        {{QStringLiteral("feed"), QVariant::fromValue(&feed)},
         {QStringLiteral("library"), QVariant::fromValue(&library)},
         {QStringLiteral("fileActions"), QVariant::fromValue(&actions)}});
    if (!root) return false;
    home = ui.find(QStringLiteral("home"));
    return home != nullptr;
  }

  owl::presentation::ui::BackStack* steps() const {
    return root->findChild<owl::presentation::ui::BackStack*>(
        QStringLiteral("steps"));
  }
  QString tab() const { return home->property("tab").toString(); }
  bool inFolder() const { return home->property("inFolder").toBool(); }
  bool shown() const { return home->isVisible(); }
  // The list on show (the folder's masonry), and where it is from its top.
  QQuickItem* list() const { return ui.find(QStringLiteral("mediaList")); }
  qreal listY() const {
    QQuickItem* view = list();
    return view ? view->property("contentY").toReal() -
                      view->property("originY").toReal()
                : -1;
  }
  bool back() const {
    bool took = false;
    QMetaObject::invokeMethod(root, "back", Q_RETURN_ARG(bool, took));
    return took;
  }

  // Into Folders and its folder by taps, the list scrolled well down by
  // the finger; where it stopped.
  qreal scrolledFolder() {
    ui.tap(ui.find(QStringLiteral("rail_folders")));
    if (!QTest::qWaitFor([this] { return tab() == QLatin1String("folders"); }))
      return -1;
    QQuickItem* row = nullptr;
    if (!QTest::qWaitFor([&] {
          row = ui.find(QStringLiteral("folderRow"));
          return row && row->isVisible();
        })) {
      return -1;
    }
    ui.tap(row);
    if (!QTest::qWaitFor([this] { return inFolder() && list(); })) return -1;
    for (int i = 0; i < 3; ++i) ui.drag(home, QPointF(0, -500));
    QTest::qWaitFor([this] { return !list()->property("moving").toBool(); });
    return listY();
  }

  // A tile on screen, below the top line: the masonry also makes those
  // just above and below the screen.
  static QQuickItem* onScreen(QQuickItem* item) {
    const QList<QQuickItem*> children = item->childItems();
    for (QQuickItem* child : children) {
      if (child->objectName() == QLatin1String("masonryTile") &&
          child->isVisible()) {
        const QPointF middle =
            child->mapToScene(QPointF(child->width(), child->height()) / 2);
        if (middle.y() > 200 && middle.y() < 700) return child;
      }
      if (QQuickItem* found = onScreen(child)) return found;
    }
    return nullptr;
  }

  // A tile on show chosen, by a tap: Home goes, as for the player.
  bool chooseATile() {
    QQuickItem* tile = onScreen(home);
    if (!tile) return false;
    ui.tap(tile);
    return QTest::qWaitFor([this] { return !shown(); });
  }
};

}  // namespace

// Back, and the X that closes a video, come back to where the user was
// (the user's request of 2026-12-16: "se você estiver no mosaico, em sei lá
// qual posição, se você clicar na mídia e depois voltar, ele volta para os
// arquivos… Eu queria voltar no mosaico naquela foto ainda, na posição
// daquela foto").
class TestUiHomeSteps : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // A picture from a folder scrolled down, then Back: the same folder,
  // scrolled where it was; then the folders, For you, and the app goes.
  void backComesToTheFolderWhereItWas() {
    Scene scene;
    QVERIFY(scene.open(150));
    const qreal where = scene.scrolledFolder();
    QVERIFY2(where > 600, qPrintable(QString::number(where)));
    QVERIFY(scene.chooseATile());
    QTRY_VERIFY(scene.steps()->depth() == 3);

    QVERIFY(scene.back());
    QTRY_VERIFY(scene.shown());
    QVERIFY(scene.inFolder());
    QCOMPARE(scene.tab(), QStringLiteral("folders"));
    QTRY_COMPARE(qRound(scene.listY()), qRound(where));
    scene.ui.shot(QStringLiteral("back-in-the-folder"));

    QVERIFY(scene.back());
    QTRY_VERIFY(!scene.inFolder());
    QCOMPARE(scene.tab(), QStringLiteral("folders"));
    QVERIFY(scene.back());
    QTRY_COMPARE(scene.tab(), QStringLiteral("foryou"));
    QTRY_VERIFY(scene.steps()->atRoot());
    QVERIFY(!scene.back());
  }

  // The sound of a step forward (the user, 2026-12-23: "toca ao avançar na
  // navegação"): Folders, its folder and the picture, each one; each Back,
  // its own; and none at all with the switch off.
  void aStepForwardSounds() {
    Scene scene;
    QVERIFY(scene.open(150));
    auto* sounds = qmlEngine(scene.root)
                       ->singletonInstance<owl::presentation::ui::UiSounds*>(
                           "io.qt.filenameprovider", "UiSounds");
    QVERIFY(sounds);
    using owl::presentation::ui::UiSounds;
    int forward = 0;
    int back = 0;
    connect(sounds, &UiSounds::played, this,
            [&forward, &back](UiSounds::Situation situation) {
              forward += situation == UiSounds::Advance ? 1 : 0;
              back += situation == UiSounds::Back ? 1 : 0;
            });
    QVERIFY(scene.scrolledFolder() > 0);
    QTRY_COMPARE(forward, 2);
    QVERIFY(scene.chooseATile());
    QTRY_COMPARE(forward, 3);
    QVERIFY(scene.back());
    QTRY_VERIFY(scene.shown());
    QVERIFY(scene.back());
    QTRY_VERIFY(!scene.inFolder());
    QCoreApplication::processEvents();
    QCOMPARE(forward, 3);
    QCOMPARE(back, 2);

    scene.prefs.setUiSounds(false);
    QSignalSpy advanced(scene.steps(),
                        &owl::presentation::ui::BackStack::advanced);
    QQuickItem* row = scene.ui.find(QStringLiteral("folderRow"));
    QVERIFY(row);
    scene.ui.tap(row);
    QTRY_COMPARE(advanced.count(), 1);
    QCOMPARE(forward, 3);
  }

  // The X (the user: "com o X voltando também"): the same as Back.
  void theXComesToTheFolderWhereItWas() {
    Scene scene;
    QVERIFY(scene.open(150));
    const qreal where = scene.scrolledFolder();
    QVERIFY(where > 600);
    QVERIFY(scene.chooseATile());
    QTRY_VERIFY(scene.steps()->depth() == 3);

    QMetaObject::invokeMethod(scene.root, "closeVideo");
    QTRY_VERIFY(scene.shown());
    QVERIFY(scene.inFolder());
    QTRY_COMPARE(qRound(scene.listY()), qRound(where));
  }
};

QTEST_MAIN(TestUiHomeSteps)
#include "tst_ui_homesteps.moc"
