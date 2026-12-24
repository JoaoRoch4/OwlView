// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QPointF>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QRectF>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariant>
#include <algorithm>
#include <memory>
#include <utility>

#include "camerahole.h"
#include "devicelist.h"
#include "fileactions_stub.h"
#include "mediaindex.h"
#include "medialist.h"
#include "medialists.h"
#include "onlinelist.h"
#include "playlistlibrary.h"
#include "playlistmodel.h"
#include "preferences.h"
#include "scenepreview_stub.h"
#include "uiharness.h"

namespace {

QUrl file(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral("/m/") + QLatin1String(name));
}

QUrl link() { return QUrl(QStringLiteral("https://x.test/v")); }

QVariant listValue(owl::library::MediaList* list) {
  return QVariant::fromValue(list);
}

// The drawer (PlaylistInfo.qml) as Main.qml makes it, over real lists: a
// library of two playlists (the first holds a.mp4 and b.mp4), a history that
// played a.mp4 and then a link (the link newest, so first), and the online
// list with that link. The history on show.
struct Scene {
  // The app's singleton, which the drawer's QML reads (main()'s in the app).
  owl::core::Preferences prefs{nullptr};
  owl::library::playlist::PlaylistLibrary library;
  owl::library::MediaLists lists;
  owl::storage::FileActions actions;
  owl::media::thumbs::ScenePreview preview;
  UiHarness ui;  // After the C++ objects: its items go first.
  QQuickItem* drawer = nullptr;

  // view: TileLayout's mode for the drawer (0 Masonry, 3 List); hide_after:
  // the header's idle time (IdleHide), out of the way unless a test is
  // about it.
  bool open(int view = 0, int hide_after = 600000) {
    QSettings().setValue(QStringLiteral("views/playlist"), view);
    // Completed first: what a library holds when it completes seeds the
    // history (the update of 2026-11-15), which isn't this test's.
    lists.classBegin();
    lists.setLibrary(&library);
    lists.componentComplete();
    library.at(0)->append({file("a.mp4"), file("b.mp4")});
    library.create();
    lists.record(file("a.mp4"), {});
    lists.record(link(), QStringLiteral("rule34 7"));
    lists.showTab(QStringLiteral("history"));
    drawer =
        ui.load(QStringLiteral("Ui"), QStringLiteral("PlaylistInfo"),
                {{QStringLiteral("list"), listValue(lists.shownList())},
                 {QStringLiteral("lists"), QVariant::fromValue(&lists)},
                 {QStringLiteral("preview"), QVariant::fromValue(&preview)},
                 {QStringLiteral("fileActions"), QVariant::fromValue(&actions)},
                 {QStringLiteral("markLinks"), true},
                 {QStringLiteral("headerHideAfter"), hide_after},
                 {QStringLiteral("open"), true}});
    if (!drawer) return false;
    // Main.qml's bindings: the list on show, and its links marked in the
    // history.
    QObject::connect(
        &lists, &owl::library::MediaLists::shownChanged, drawer, [this] {
          drawer->setProperty("list", listValue(lists.shownList()));
          drawer->setProperty("markLinks",
                              lists.shownTab() == QLatin1String("history"));
        });
    return true;
  }

  // Shows tab and waits until its first entry, named first, is on screen
  // (TileLayout lays a list out a while after it changes: a touch before
  // would land on the last list's tiles).
  bool show(const QString& tab, const QString& first) {
    lists.showTab(tab);
    return QTest::qWaitFor([&] {
      QQuickItem* found = tile(0);
      return found && found->property("label").toString() == first;
    });
  }

  QQuickItem* tile(int row) const {
    return ui.find(QStringLiteral("tile") + QString::number(row));
  }

  QQuickItem* in(int row, const char* name) const {
    QQuickItem* found = tile(row);
    return found ? UiHarness::inside(found, QLatin1String(name)) : nullptr;
  }
};

}  // namespace

// The playlist drawer as the finger uses it (the user's rule of 2026-11-15:
// every addition tested through the screen too), over the history, the
// online list and a playlist.
class TestUiDrawer : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Every test starts with no saved state, the views and tabs included.
  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    QSettings().clear();
  }

  // The camera's hole over the drawer: no button of the header is behind it,
  // and the header is no taller for it (the user, 2026-12-24).
  void theHeaderLeavesTheCameraItsPlace() {
    Scene scene;
    QVERIFY(scene.open());
    const QQuickItem* header = scene.ui.find(QStringLiteral("drawerHeader"));
    const QQuickItem* search = scene.ui.find(QStringLiteral("headerSearch"));
    QVERIFY(header && search);
    const QQuickItem* row = search->parentItem();
    const qreal height = header->height();
    // As Android's cutout, which the test's window has none of.
    QQmlComponent hole(qmlEngine(scene.drawer));
    hole.setData(
        "import QtQuick\n"
        "QtObject {\n"
        "    required property Item item\n"
        "    Component.onCompleted: item.SafeArea.additionalMargins.top = 40\n"
        "}\n",
        QUrl());
    const std::unique_ptr<QObject> made(hole.createWithInitialProperties(
        {{QStringLiteral("item"), QVariant::fromValue(scene.drawer)}}));
    QVERIFY2(made, qPrintable(hole.errorString()));
    auto* camera = qmlEngine(scene.drawer)
                       ->singletonInstance<owl::android::screen::CameraHole*>(
                           "io.qt.filenameprovider", "CameraHole");
    QVERIFY(camera);
    const qreal middle = header->mapToScene({header->width() / 2, 0}).x();
    const QRectF place(middle - 14, 0, 28, 40);
    // How many show, and whether one is behind the camera.
    const auto behind = [&] {
      int shown = 0;
      bool one = false;
      for (const QQuickItem* item : row->childItems()) {
        if (!item->isVisible() || item->width() <= 0) continue;
        ++shown;
        const qreal x = item->mapToScene(QPointF()).x();
        one = one || (x < place.right() && x + item->width() > place.left());
      }
      return std::pair(shown, one);
    };
    const auto [shown, before] = behind();
    QVERIFY(before);
    camera->setTop(place);
    QTRY_COMPARE(behind(), std::pair(shown, false));
    QCOMPARE(header->height(), height);
    scene.ui.shot(QStringLiteral("camera"));
  }

  // The header goes a second after a touch on the drawer (the user's
  // request, 2026-11-19; 1 s since 2026-11-20), and a pull down at the
  // list's top brings it back.
  void theHeaderHidesAndAPullBringsItBack() {
    Scene scene;
    QVERIFY(scene.open(0, 1000));
    QQuickItem* search = scene.ui.find(QStringLiteral("headerSearch"));
    QVERIFY(search);
    QQuickItem* tiles = scene.ui.find(QStringLiteral("drawerTiles"));
    QVERIFY(tiles);
    // Opened, it stays until the first touch.
    QElapsedTimer elapsed;
    elapsed.start();
    QTRY_VERIFY(elapsed.elapsed() > 600);
    QVERIFY(search->isVisible());
    scene.ui.press(tiles);
    scene.ui.lift();
    QTRY_VERIFY(!search->isVisible());
    scene.ui.drag(tiles, QPointF(0, 150));
    QTRY_VERIFY(search->isVisible());
  }

  // The header floats over the list, taking no room of its own (the user's
  // request, 2026-11-20: "o cabeçalho das gavetas fica em cima não ocupando
  // espaço com sombra"): the list runs under it from the drawer's top, its
  // first frame starts below it, and once it goes the frames move up into
  // its place.
  void theListRunsUnderTheHeader() {
    Scene scene;
    QVERIFY(scene.open(0, 1000));
    QQuickItem* header = scene.ui.find(QStringLiteral("drawerHeader"));
    QVERIFY(header);
    QQuickItem* tiles = scene.ui.find(QStringLiteral("drawerTiles"));
    QVERIFY(tiles);
    QTRY_VERIFY(scene.tile(0));
    const qreal header_bottom =
        header->mapToScene(QPointF(0, header->height())).y();
    QVERIFY(header_bottom > 40);
    QVERIFY(tiles->mapToScene(QPointF()).y() < header_bottom);
    QTRY_VERIFY(scene.tile(0)->mapToScene(QPointF()).y() >= header_bottom - 1);
    const qreal first = scene.tile(0)->mapToScene(QPointF()).y();
    scene.ui.press(tiles);
    scene.ui.lift();
    QTRY_VERIFY(!header->isVisible());
    QTRY_VERIFY(scene.tile(0)->mapToScene(QPointF()).y() < first - 40);
  }

  // The search open keeps the header.
  void anOpenSearchKeepsTheHeader() {
    Scene scene;
    QVERIFY(scene.open(0, 300));
    QQuickItem* search = scene.ui.find(QStringLiteral("headerSearch"));
    QVERIFY(search);
    scene.ui.tap(search);
    QTRY_VERIFY(scene.drawer->property("searchOpen").toBool());
    QElapsedTimer elapsed;
    elapsed.start();
    QTRY_VERIFY(elapsed.elapsed() > 600);
    QVERIFY(search->isVisible());
  }

  // The tabs start with the history and the online list; a tap shows one.
  void historyAndOnlineComeFirst() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.ui.find(QStringLiteral("tab1")));
    // Each with an SVG, no emoji (2026-11-24): a clock, a globe.
    QCOMPARE(scene.ui.find(QStringLiteral("tab0"))->property("label"),
             QVariant(QStringLiteral("History")));
    QCOMPARE(scene.ui.find(QStringLiteral("tab0"))->property("iconName"),
             QVariant(QStringLiteral("history")));
    QCOMPARE(scene.ui.find(QStringLiteral("tab1"))->property("label"),
             QVariant(QStringLiteral("Online")));
    QCOMPARE(scene.ui.find(QStringLiteral("tab1"))->property("iconName"),
             QVariant(QStringLiteral("globe")));
    scene.ui.tap(scene.ui.find(QStringLiteral("tab1")));
    QTRY_COMPARE(scene.lists.shownTab(), QStringLiteral("online"));
    QTRY_COMPARE(
        scene.drawer->property("list").value<owl::library::MediaList*>(),
        static_cast<owl::library::MediaList*>(scene.lists.online()));
  }

  // In the history a link wears the globe, a file doesn't, and each entry
  // offers the plus (to a playlist) instead of the x.
  void historyMarksLinksAndOffersPlus() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.in(1, "onlineBadge"));
    scene.ui.shot(QStringLiteral("history"));
    QVERIFY(scene.in(0, "onlineBadge")->isVisible());   // The link, newest.
    QVERIFY(!scene.in(1, "onlineBadge")->isVisible());  // The file.
    QCOMPARE(scene.in(0, "tileAction")->property("icon"),
             QVariant(QStringLiteral("plus")));
    QCOMPARE(scene.in(1, "tileAction")->property("icon"),
             QVariant(QStringLiteral("plus")));
  }

  // The header offers what the list allows: the history clears, the online
  // list doesn't, a playlist adds too; every one sorts (the fixed lists since
  // 2026-11-18, the user's request).
  void headerFollowsTheList() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.ui.find(QStringLiteral("headerBin")));
    QVERIFY(scene.ui.find(QStringLiteral("headerSort"))->isVisible());
    QVERIFY(scene.ui.find(QStringLiteral("headerBin"))->isVisible());
    QVERIFY(!scene.ui.find(QStringLiteral("headerAdd"))->isVisible());
    scene.lists.showTab(QStringLiteral("online"));
    QTRY_VERIFY(!scene.ui.find(QStringLiteral("headerBin"))->isVisible());
    scene.ui.shot(QStringLiteral("online"));
    scene.lists.showTab(QStringLiteral("0"));
    QTRY_VERIFY(scene.ui.find(QStringLiteral("headerSort"))->isVisible());
    QVERIFY(scene.ui.find(QStringLiteral("headerAdd"))->isVisible());
    QVERIFY(scene.ui.find(QStringLiteral("headerBin"))->isVisible());
    scene.ui.shot(QStringLiteral("playlist"));
  }

  // The user's request of 2026-11-16: open, the drawer takes the whole
  // screen in portrait too (90 % of it before), square-edged, and its frames
  // the whole width but for its margins.
  void theDrawerFillsTheScreen() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.tile(0));
    QCOMPARE(scene.drawer->x(), 0.0);
    QCOMPARE(scene.drawer->width(), qreal(scene.ui.view().width()));
    QCOMPARE(scene.drawer->property("radius").toReal(), 0.0);
    // The masonry's columns run from one edge of the screen to the other,
    // over the drawer's side margins (the user, 2026-12-16: "faz as imagens
    // irem de uma ponta a outra ... sem barra na lateral").
    QTRY_VERIFY(scene.tile(1));
    qreal left = scene.drawer->width();
    qreal right = 0;
    for (int row = 0; row < 2; ++row) {
      const QRectF place = scene.tile(row)->mapRectToScene(
          QRectF(0, 0, scene.tile(row)->width(), scene.tile(row)->height()));
      left = std::min(left, place.left());
      right = std::max(right, place.right());
    }
    QCOMPARE(left, 0.0);
    QCOMPARE(right, scene.drawer->width());
  }

  // On its side too (the user, 2026-12-16: "faz o modo masonry funcionar
  // na horizontal"): the drawer takes the screen, and the masonry's columns
  // run from one edge to the other.
  void theMasonryFillsALandscapeScreen() {
    Scene scene;
    scene.ui.view().resize(802, 360);
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.tile(0));
    QTRY_COMPARE(scene.drawer->width(), qreal(scene.ui.view().width()));
    // Two columns, set in the menu: on its side Auto shows one.
    QObject* layout = scene.ui.find(QStringLiteral("drawerTiles"))
                          ->property("layout")
                          .value<QObject*>();
    QVERIFY(layout);
    layout->setProperty("columns", 2);
    QTRY_VERIFY(scene.tile(1));
    const auto edges = [&scene] {
      qreal left = scene.drawer->width();
      qreal right = 0;
      for (int row = 0; row < 2; ++row) {
        const QRectF place = scene.tile(row)->mapRectToScene(
            QRectF(0, 0, scene.tile(row)->width(), scene.tile(row)->height()));
        left = std::min(left, place.left());
        right = std::max(right, place.right());
      }
      return std::pair(left, right);
    };
    QTRY_COMPARE(edges().first, 0.0);
    QTRY_COMPARE(edges().second, scene.drawer->width());
    scene.ui.shot(QStringLiteral("drawer-landscape"));
  }

  // The list's place is kept only when an entry is opened from it (the
  // user's choice of 2026-11-20, after AutorTodo's "o cursor te leva para o
  // último item"): scrolled and closed, the drawer opens at the top again;
  // an entry opened from the scrolled list, it opens there.
  void thePlaceIsKeptOnlyWhenAnEntryIsOpened() {
    Scene scene;
    QVERIFY(scene.open(3));
    QList<QUrl> many;
    for (int i = 0; i < 40; ++i) {
      many << file(qPrintable(
          QStringLiteral("f%1.mp4").arg(i, 2, 10, QLatin1Char('0'))));
    }
    scene.library.at(0)->append(many);
    QVERIFY(scene.show(QStringLiteral("0"), QStringLiteral("a.mp4")));
    QQuickItem* tiles = scene.ui.find(QStringLiteral("drawerTiles"));
    QVERIFY(tiles);
    const auto top = [tiles] {
      int row = -1;
      QMetaObject::invokeMethod(tiles, "topSourceRow", Q_RETURN_ARG(int, row));
      return row;
    };
    const auto reopen = [&scene] {
      scene.drawer->setProperty("open", false);
      QTRY_VERIFY(!scene.drawer->isVisible());
      scene.drawer->setProperty("open", true);
      QTRY_VERIFY(scene.drawer->isVisible());
    };
    QCOMPARE(top(), 0);
    scene.ui.drag(tiles, QPointF(0, -500));
    QTRY_VERIFY(top() > 3);
    reopen();
    QTRY_COMPARE(top(), 0);
    // Scrolled again, and an entry opened from there.
    scene.ui.drag(tiles, QPointF(0, -500));
    QTRY_VERIFY(top() > 3);
    QTRY_VERIFY(tiles->property("moving").toBool() == false);
    const int kept = top();
    QSignalSpy tapped(scene.drawer, SIGNAL(itemTapped(int)));
    QQuickItem* entry = scene.tile(kept + 1);
    QVERIFY(entry);
    scene.ui.tap(entry);
    QTRY_COMPARE(tapped.count(), 1);
    reopen();
    QTRY_COMPARE(top(), kept);
  }

  // A tap on an entry passes its row on (Main.qml plays from the list).
  void tappingAnEntryPassesItsRow() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.tile(1));
    QSignalSpy tapped(scene.drawer, SIGNAL(itemTapped(int)));
    scene.ui.tap(scene.tile(1));
    QTRY_COMPARE(tapped.count(), 1);
    QCOMPARE(tapped.at(0).at(0).toInt(), 1);
  }

  // The + of a history entry asks to add that entry to a playlist.
  void plusAsksToAddTheEntry() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.in(1, "tileAction"));
    QSignalSpy asked(scene.drawer, SIGNAL(addToPlaylistTapped(QUrl)));
    scene.ui.tap(scene.in(1, "tileAction"));
    QTRY_COMPARE(asked.count(), 1);
    QCOMPARE(asked.at(0).at(0).toUrl(), file("a.mp4"));
  }

  // A playlist's entry closes with ✕, and leaves the playlist.
  void crossRemovesFromAPlaylist() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.show(QStringLiteral("0"), QStringLiteral("a.mp4")));
    QTRY_COMPARE(scene.in(0, "tileAction")
                     ? scene.in(0, "tileAction")->property("icon")
                     : QVariant(),
                 QVariant(QStringLiteral("x")));
    scene.ui.tap(scene.in(0, "tileAction"));
    QTRY_COMPARE(scene.library.at(0)->count(), 1);
    QCOMPARE(scene.library.at(0)->source(0), file("b.mp4"));
  }

  // What plays is marked where it is in the list on show: in the history by
  // its source (it plays from a copy of the list).
  void theEntryPlayingIsMarked() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.tile(1));
    scene.drawer->setProperty("currentSource", file("a.mp4"));
    QTRY_VERIFY(scene.tile(1)->property("current").toBool());
    QVERIFY(!scene.tile(0)->property("current").toBool());
    scene.ui.shot(QStringLiteral("current"));
  }

  // "📱 Device": the phone's videos (MediaIndex), each with + (to a
  // playlist), no bin, no sorting.
  void theDeviceTabListsThePhonesVideos() {
    QTemporaryDir dir;
    QFile video(dir.filePath(QStringLiteral("clip.mp4")));
    QVERIFY(video.open(QIODevice::WriteOnly));
    video.write("x");
    video.close();
    owl::library::database::MediaIndex index({dir.path()});
    index.rescan();
    QTRY_VERIFY(!index.scanning());
    Scene scene;
    QVERIFY(scene.open());
    scene.lists.device()->setIndex(&index);
    QVERIFY(scene.show(QStringLiteral("device"), QStringLiteral("clip.mp4")));
    scene.ui.shot(QStringLiteral("device"));
    QCOMPARE(scene.in(0, "tileAction")->property("icon"),
             QVariant(QStringLiteral("plus")));
    QVERIFY(!scene.in(0, "onlineBadge")->isVisible());
    QVERIFY(!scene.ui.find(QStringLiteral("headerBin"))->isVisible());
    QVERIFY(scene.ui.find(QStringLiteral("headerSort"))->isVisible());
  }

  // The search (🔍) and the sort on every list, in the window: in portrait
  // (the phone's 360 wide) the corner buttons wait for the drawer to close
  // (Main.qml's cornerOverDrawers), so the header has the whole width.
  void theSearchAndSortShowOnEveryList() {
    Scene scene;
    QVERIFY(scene.open());
    const qreal free_right = scene.ui.view().width();
    for (const QString& tab :
         {QStringLiteral("history"), QStringLiteral("online"),
          QStringLiteral("device"), QStringLiteral("0")}) {
      scene.lists.showTab(tab);
      QTRY_COMPARE(scene.lists.shownTab(), tab);
      for (const QString& name :
           {QStringLiteral("headerSearch"), QStringLiteral("headerSort")}) {
        QQuickItem* button = nullptr;
        QTRY_VERIFY((button = scene.ui.find(name)));
        QTRY_VERIFY2(button->isVisible() && button->width() > 0,
                     qPrintable(tab + u' ' + name));
        const QRectF place = button->mapRectToScene(
            QRectF(0, 0, button->width(), button->height()));
        QVERIFY2(place.left() >= 0 && place.right() <= free_right,
                 qPrintable(QStringLiteral("%1 %2: %3..%4, free up to %5")
                                .arg(tab, name)
                                .arg(place.left())
                                .arg(place.right())
                                .arg(free_right)));
      }
      scene.ui.shot(QStringLiteral("header-") + tab);
    }
  }

  // A fixed list's order, picked in the sort menu: the history by name puts
  // the file before the link (newest first otherwise), "Newest first" brings
  // the list's own order back. A playlist's Scramble and Reverse aren't
  // offered there. The frames are named by their row in the list (tile0 the
  // link, tile1 a.mp4), so their places on screen tell the order.
  void sortingAFixedListOrdersItsFrames() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.tile(1));
    QCOMPARE(scene.tile(0)->property("label").toString(),
             QStringLiteral("rule34 7"));
    QCOMPARE(scene.tile(1)->property("label").toString(),
             QStringLiteral("a.mp4"));
    // The reading order of a frame in the masonry: its line, then its
    // place across it.
    const auto top = [&scene](int row) {
      QQuickItem* tile = scene.tile(row);
      if (!tile) return -1.0;
      const QPointF place = tile->mapToScene(QPointF(0, 0));
      return place.y() * 10000 + place.x();
    };
    QTRY_VERIFY(top(0) < top(1));  // Newest first: the link.
    scene.ui.tap(scene.ui.find(QStringLiteral("headerSort")));
    QTRY_VERIFY(scene.ui.find(QStringLiteral("sortNameUp")) &&
                scene.ui.find(QStringLiteral("sortNameUp"))->isVisible());
    // Scramble in a fixed list too (the user, 2026-12-18: "nem aparece
    // embaralhar aí").
    QVERIFY(scene.ui.find(QStringLiteral("sortScramble"))->isVisible());
    QVERIFY(!scene.ui.find(QStringLiteral("sortReverse"))->isVisible());
    QVERIFY(scene.ui.find(QStringLiteral("sortOwn"))->isVisible());
    scene.ui.shot(QStringLiteral("menu"));
    scene.ui.tap(scene.ui.find(QStringLiteral("sortNameUp")));
    QTRY_VERIFY(top(1) < top(0));  // By name: a.mp4 first.
    scene.ui.shot(QStringLiteral("by-name"));
    scene.ui.tap(scene.ui.find(QStringLiteral("headerSort")));
    QTRY_VERIFY(scene.ui.find(QStringLiteral("sortOwn")) &&
                scene.ui.find(QStringLiteral("sortOwn"))->isVisible());
    scene.ui.tap(scene.ui.find(QStringLiteral("sortOwn")));
    QTRY_VERIFY(top(0) < top(1));
  }

  // What the drawer hands the player on a tap (Main.qml's playInOrder):
  // the whole list in the order shown, by name after the sort, the list's
  // own after "Newest first".
  void theShownOrderFollowsTheSort() {
    Scene scene;
    QVERIFY(scene.open());
    // A typed QML function (shownOrder(): list<url>) is registered as
    // returning a QList<QUrl>: asked for a QVariant, invokeMethod() finds no
    // such method and calls nothing.
    const auto shown = [&scene] {
      QList<QUrl> order;
      if (!QMetaObject::invokeMethod(scene.drawer, "shownOrder",
                                     Q_RETURN_ARG(QList<QUrl>, order))) {
        qWarning("shownOrder() couldn't be called");
      }
      return order;
    };
    QTRY_COMPARE(shown(), scene.lists.history()->sources());
    scene.ui.tap(scene.ui.find(QStringLiteral("headerSort")));
    QTRY_VERIFY(scene.ui.find(QStringLiteral("sortNameUp")) &&
                scene.ui.find(QStringLiteral("sortNameUp"))->isVisible());
    scene.ui.tap(scene.ui.find(QStringLiteral("sortNameUp")));
    QTRY_COMPARE(shown(), QList<QUrl>({file("a.mp4"), link()}));
  }

  // In List, a playlist's entry is dragged by its ≡ two places down.
  void draggingAnEntryMovesIt() {
    Scene scene;
    QVERIFY(scene.open(3));  // List.
    scene.library.at(0)->append({file("c.mp4")});
    QVERIFY(scene.show(QStringLiteral("0"), QStringLiteral("a.mp4")));
    QTRY_VERIFY(scene.in(2, "lineHandle"));
    QQuickItem* handle = scene.in(0, "lineHandle");
    QVERIFY(handle->isVisible());
    const qreal step = scene.tile(1)->mapToScene(QPointF()).y() -
                       scene.tile(0)->mapToScene(QPointF()).y();
    QVERIFY(step > 0);
    // Past the drag threshold, which the handle's translation leaves out.
    scene.ui.drag(handle, QPointF(0, (2 * step) + 12));
    QTRY_COMPARE(scene.library.at(0)->source(2), file("a.mp4"));
    QCOMPARE(scene.library.at(0)->source(0), file("b.mp4"));
  }

  // The universal masonry (the user's request of 2026-12-16): in the
  // playlist's Masonry a frame held and slid onto another's place moves the
  // entry there, the masonry doing the move and the drawer only showing it.
  // The frames lie in two columns: a and b side by side, c under a. Held on
  // its name (on a video's picture a hold shows its scenes).
  void holdingAFrameInTheMasonryMovesIt() {
    Scene scene;
    QVERIFY(scene.open());
    scene.library.at(0)->append({file("c.mp4")});
    QVERIFY(scene.show(QStringLiteral("0"), QStringLiteral("a.mp4")));
    QTRY_VERIFY(scene.tile(2));
    const QPointF onto = scene.tile(2)->mapToScene(
        QPointF(scene.tile(2)->width() / 2, scene.tile(2)->height() / 2));
    QQuickItem* name = scene.in(0, "tileLabel");
    QVERIFY(name);
    scene.ui.press(name);
    scene.ui.keep(900);
    const QPointF held =
        name->mapToScene(QPointF(name->width() / 2, name->height() / 2));
    scene.ui.slide(onto - held);
    scene.ui.shot(QStringLiteral("dragging"));
    scene.ui.lift();
    QTRY_COMPARE(scene.library.at(0)->source(2), file("a.mp4"));
    QCOMPARE(scene.library.at(0)->source(0), file("b.mp4"));
    QCOMPARE(scene.library.at(0)->source(1), file("c.mp4"));
    QObject* menu =
        scene.drawer->findChild<QObject*>(QStringLiteral("itemMenu"));
    QVERIFY(!menu || !menu->property("opened").toBool());
  }

  // The finger pushes the drawer back out (the user's AutorTodo: "gesto para
  // a esquerda fecha a playlist"): it follows, and past a third of the way it
  // closes; a small push slides back; a flick the other way closes it too.
  void aPushClosesTheDrawer_data() {
    QTest::addColumn<int>("by");
    QTest::addColumn<int>("steps");
    QTest::addColumn<bool>("stays");
    QTest::newRow("out of its side") << 240 << 12 << false;
    QTest::newRow("a little, slowly") << 60 << 60 << true;
    QTest::newRow("a flick the other way") << -120 << 4 << false;
  }

  void aPushClosesTheDrawer() {
    QFETCH(const int, by);
    QFETCH(const int, steps);
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.show(QStringLiteral("0"), QStringLiteral("a.mp4")));
    // From the frame with room on that side of it.
    QTRY_VERIFY(scene.tile(1));
    QQuickItem* name = scene.in(by < 0 ? 1 : 0, "tileLabel");
    QVERIFY(name);
    const int before = scene.lists.shownList()->rowCount();
    scene.ui.press(name);
    scene.ui.slide(QPointF(by, 0), steps);
    if (by > 100) QVERIFY(scene.drawer->property("dragOpen").toReal() < 0.7);
    scene.ui.lift();
    QTEST(scene.drawer->property("open").toBool(), "stays");
    QCOMPARE(scene.drawer->property("dragOpen").toReal(), -1.0);
    QVERIFY(!scene.drawer->property("dragging").toBool());
    QCOMPARE(scene.lists.shownList()->rowCount(), before);
  }

  // A scroll is the list's: the drawer stays.
  void aScrollIsNoPush() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.show(QStringLiteral("0"), QStringLiteral("a.mp4")));
    QQuickItem* name = scene.in(0, "tileLabel");
    QVERIFY(name);
    scene.ui.drag(name, QPointF(20, -200));
    QVERIFY(scene.drawer->property("open").toBool());
    QCOMPARE(scene.drawer->property("dragOpen").toReal(), -1.0);
  }

  // Held still, a frame in the masonry opens its menu, as everywhere else,
  // and moves nothing.
  void aFrameHeldStillOpensItsMenu() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.show(QStringLiteral("0"), QStringLiteral("a.mp4")));
    scene.ui.press(scene.in(1, "tileLabel"));
    scene.ui.keep(900);
    scene.ui.lift();
    QObject* menu = nullptr;
    QTRY_VERIFY((menu = scene.drawer->findChild<QObject*>(
                     QStringLiteral("itemMenu"))) &&
                menu->property("opened").toBool());
    QCOMPARE(scene.library.at(0)->source(0), file("a.mp4"));
    QCOMPARE(scene.library.at(0)->source(1), file("b.mp4"));
  }

  // A drawer's masonry fits as many columns as its setting asks: one makes
  // each frame as wide as the screen, kept for the drawer.
  void oneColumnTakesTheWholeWidth() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.show(QStringLiteral("0"), QStringLiteral("a.mp4")));
    QTRY_VERIFY(scene.tile(1));
    QTRY_VERIFY(scene.tile(0)->mapToScene(QPointF()).y() ==
                scene.tile(1)->mapToScene(QPointF()).y());
    QQuickItem* tiles = scene.ui.find(QStringLiteral("drawerTiles"));
    QObject* layout = tiles->property("layout").value<QObject*>();
    QVERIFY(layout);
    layout->setProperty("columns", 1);
    QTRY_COMPARE(scene.tile(0)->width(), scene.drawer->width());
    QTRY_VERIFY(scene.tile(1)->mapToScene(QPointF()).y() >
                scene.tile(0)->mapToScene(QPointF()).y());
    scene.ui.shot(QStringLiteral("one-column"));
  }
};

QTEST_MAIN(TestUiDrawer)
#include "tst_ui_drawer.moc"
