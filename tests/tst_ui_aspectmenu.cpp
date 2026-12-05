// SPDX-License-Identifier: BSD-3-Clause

#include <QMetaObject>
#include <QPoint>
#include <QPointF>
#include <QQuickItem>
#include <QRectF>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>
#include <memory>

#include "drawwindows.h"
#include "fileactions_stub.h"
#include "preferences.h"
#include "uiharness.h"
#include "videoaspect.h"

// The paused video's menu and its aspect submenu (the user's request of
// 2026-11-28), by the screen: ItemActions as UiMain's playingActions, with
// the stage's VideoAspect; the menu's "Aspect ratio" row opens AspectMenu,
// a tap on a shape sets it in C++, the current one shows checked, and its
// back row returns to the item menu. Another ItemActions (the browser's,
// the playlist's) has no such row.
class TestUiAspectMenu : public QObject {
  Q_OBJECT

  struct Scene {
    owl::core::Preferences prefs{nullptr};
    owl::storage::FileActions actions;
    owl::media::playback::VideoAspect aspect;
    owl::presentation::style::DrawVideoMenu look;
    UiHarness ui;  // After the C++ objects: its items go first.
    QQuickItem* menu = nullptr;

    bool load(bool video) {
      QVariantMap properties{
          {QStringLiteral("fileActions"), QVariant::fromValue(&actions)}};
      if (video) {
        properties.insert(QStringLiteral("aspect"),
                          QVariant::fromValue(&aspect));
        properties.insert(QStringLiteral("draw"), QVariant::fromValue(&look));
      }
      menu = ui.load(QStringLiteral("MediaPlayer"),
                     QStringLiteral("ItemActions"), properties);
      return menu != nullptr && QTest::qWaitForWindowExposed(&ui.view());
    }

    // A hold on the paused video, in the middle of the window.
    bool open() {
      QQuickItem* on = ui.view().rootObject();
      return QMetaObject::invokeMethod(
          menu, "openFor",
          Q_ARG(QUrl, QUrl::fromLocalFile(QStringLiteral("/m/a.mp4"))),
          Q_ARG(QString, QStringLiteral("a.mp4")), Q_ARG(int, 0),
          Q_ARG(QQuickItem*, on), Q_ARG(double, 60.0), Q_ARG(double, 200.0));
    }

    // What happened between the tap and the submenu, for a failure's
    // message: each signal on the way counted (watch() before the tap).
    std::unique_ptr<QSignalSpy> triggered, menu_closed, about_to_show, opened,
        aspect_closed;
    // Where the tap went and where the menu was then, in the scene.
    QPoint tapped;
    QRectF menu_rect;
    bool menu_was_open = false;

    QObject* itemMenu() const {
      return menu->findChild<QObject*>(QStringLiteral("itemMenu"));
    }

    // The item menu has finished coming in (its enter transition).
    bool menuOpened() const {
      const QObject* item_menu = itemMenu();
      return item_menu != nullptr && item_menu->property("opened").toBool();
    }

    void watch(QQuickItem* row) {
      QObject* item_menu = itemMenu();
      // Where UiHarness::tap() puts the finger: the row's middle.
      tapped = row->mapToScene(QPointF(row->width() / 2, row->height() / 2))
                   .toPoint();
      if (item_menu != nullptr) {
        menu_was_open = item_menu->property("opened").toBool();
        auto* glass = item_menu->property("background").value<QQuickItem*>();
        if (glass != nullptr) {
          menu_rect = glass->mapRectToScene(
              QRectF(0, 0, glass->width(), glass->height()));
        }
      }
      QObject* aspect_menu =
          menu->findChild<QObject*>(QStringLiteral("aspectMenu"));
      triggered = std::make_unique<QSignalSpy>(row, SIGNAL(triggered()));
      if (item_menu != nullptr) {
        menu_closed = std::make_unique<QSignalSpy>(item_menu, SIGNAL(closed()));
      }
      if (aspect_menu != nullptr) {
        about_to_show =
            std::make_unique<QSignalSpy>(aspect_menu, SIGNAL(aboutToShow()));
        opened = std::make_unique<QSignalSpy>(aspect_menu, SIGNAL(opened()));
        aspect_closed =
            std::make_unique<QSignalSpy>(aspect_menu, SIGNAL(closed()));
      }
    }

    static QString count(const std::unique_ptr<QSignalSpy>& spy) {
      return spy ? QString::number(spy->count()) : QStringLiteral("none");
    }

    // The two popups' state and the signals seen, for a failure's message.
    QString state() const {
      const QObject* aspect_menu =
          menu->findChild<QObject*>(QStringLiteral("aspectMenu"));
      return QStringLiteral(
                 "busy %1 aspectNext %2 menuNext %3 aspectMenu %4 | row "
                 "triggered %5, menu closed %6, submenu aboutToShow %7 "
                 "opened %8 closed %9")
                 .arg(menu->property("busy").toBool())
                 .arg(menu->property("aspectNext").toBool())
                 .arg(menu->property("menuNext").toBool())
                 .arg(aspect_menu == nullptr
                          ? QStringLiteral("missing")
                          : QString::number(
                                aspect_menu->property("opened").toBool()))
                 .arg(count(triggered), count(menu_closed),
                      count(about_to_show), count(opened),
                      count(aspect_closed)) +
             QStringLiteral(" | tap at %1,%2 menu %3,%4 %5x%6 open %7")
                 .arg(tapped.x())
                 .arg(tapped.y())
                 .arg(menu_rect.x())
                 .arg(menu_rect.y())
                 .arg(menu_rect.width())
                 .arg(menu_rect.height())
                 .arg(menu_was_open);
    }

    QQuickItem* shown(const QString& name) const {
      QQuickItem* item = ui.find(name);
      return item != nullptr && item->isVisible() && item->height() > 0
                 ? item
                 : nullptr;
    }
  };

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // Hold, "Aspect ratio", 21:9: the stage's aspect is 21:9, the submenu
  // closes, and the next time it shows 21:9 checked.
  void aShapeChosenReachesTheStage() {
    Scene scene;
    QVERIFY(scene.load(true));
    QVERIFY(scene.open());
    QQuickItem* row = nullptr;
    QTRY_VERIFY((row = scene.shown(QStringLiteral("aspectRow"))) != nullptr);
    // A tap during the menu's enter transition can miss it.
    QTRY_VERIFY(scene.menuOpened());
    scene.watch(row);
    scene.ui.tap(row);
    QQuickItem* wide = nullptr;
    QTRY_VERIFY2(
        (wide = scene.shown(QStringLiteral("aspectChoice-3"))) != nullptr,
        qPrintable(scene.state()));
    scene.ui.tap(wide);
    QTRY_COMPARE(scene.aspect.mode(),
                 owl::media::playback::VideoAspect::Ratio21x9);
    QTRY_VERIFY(scene.shown(QStringLiteral("aspectChoice-3")) == nullptr);

    QVERIFY(scene.open());
    QTRY_VERIFY((row = scene.shown(QStringLiteral("aspectRow"))) != nullptr);
    QTRY_VERIFY(scene.menuOpened());
    scene.ui.tap(row);
    QTRY_VERIFY((wide = scene.shown(QStringLiteral("aspectChoice-3"))) !=
                nullptr);
    QQuickItem* check = UiHarness::inside(wide, QStringLiteral("aspectCheck"));
    QVERIFY(check != nullptr);
    QTRY_VERIFY(check->isVisible());
    QQuickItem* automatic = scene.shown(QStringLiteral("aspectChoice-0"));
    QVERIFY(automatic != nullptr);
    QVERIFY(!UiHarness::inside(automatic, QStringLiteral("aspectCheck"))
                 ->isVisible());
    // Back to Automatic: the stage's own rule again.
    scene.ui.tap(automatic);
    QTRY_COMPARE(scene.aspect.mode(), owl::media::playback::VideoAspect::Auto);
  }

  // The submenu's back row: the item menu again, its actions there.
  void theBackRowReturnsToTheMenu() {
    Scene scene;
    QVERIFY(scene.load(true));
    QVERIFY(scene.open());
    QQuickItem* row = nullptr;
    QTRY_VERIFY((row = scene.shown(QStringLiteral("aspectRow"))) != nullptr);
    // A tap during the menu's enter transition can miss it.
    QTRY_VERIFY(scene.menuOpened());
    scene.watch(row);
    scene.ui.tap(row);
    QQuickItem* back = nullptr;
    QTRY_VERIFY2((back = scene.shown(QStringLiteral("aspectBack"))) != nullptr,
                 qPrintable(scene.state()));
    scene.ui.tap(back);
    QTRY_VERIFY(scene.shown(QStringLiteral("aspectRow")) != nullptr);
    QTRY_VERIFY(scene.shown(QStringLiteral("aspectBack")) == nullptr);
    QCOMPARE(scene.aspect.mode(), owl::media::playback::VideoAspect::Auto);
    // The menu is busy throughout: the player's controls stay.
    QVERIFY(scene.menu->property("busy").toBool());
  }

  // An item's menu elsewhere (the browser, a playlist) has no aspect.
  void anItemsMenuHasNoAspect() {
    Scene scene;
    QVERIFY(scene.load(false));
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.menu->property("busy").toBool());
    QVERIFY(scene.shown(QStringLiteral("aspectRow")) == nullptr);
  }
};

QTEST_MAIN(TestUiAspectMenu)
#include "tst_ui_aspectmenu.moc"
