// SPDX-License-Identifier: BSD-3-Clause

// The item's context menu (ItemActions' SmoothMenu) in a window shorter
// than it: kept inside the window, its rows scroll up and down under the
// finger (the user's request of 2026-12-08: "o scroll também no menu de
// contexto"). The stub's one action makes a short menu, so the window is
// made shorter still.

#include <QMetaObject>
#include <QPointF>
#include <QQuickItem>
#include <QSize>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "fileactions_stub.h"
#include "preferences.h"
#include "uiharness.h"

class TestUiItemMenu : public QObject {
  Q_OBJECT

  // The app's singleton (main()'s in the app): the menus' glass reads it.
  owl::core::Preferences prefs_{nullptr};

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Taller than the window: it fits inside it, and its list scrolls.
  void scrollsWhenTallerThanTheWindow() {
    owl::storage::FileActions actions;
    constexpr int kWindowHeight = 100;
    UiHarness ui(QSize(360, kWindowHeight));
    QQuickItem* actions_item = ui.load(
        QStringLiteral("MediaPlayer"), QStringLiteral("ItemActions"),
        {{QStringLiteral("fileActions"), QVariant::fromValue(&actions)}});
    QVERIFY(actions_item);
    QVERIFY(QTest::qWaitForWindowExposed(&ui.view()));
    QVERIFY(QMetaObject::invokeMethod(
        actions_item, "openFor",
        Q_ARG(QUrl, QUrl::fromLocalFile(QStringLiteral("/m/a.mp4"))),
        Q_ARG(QString, QStringLiteral("a.mp4")), Q_ARG(int, 0),
        Q_ARG(QQuickItem*, ui.view().rootObject()), Q_ARG(double, 60.0),
        Q_ARG(double, 50.0)));
    QObject* menu =
        actions_item->findChild<QObject*>(QStringLiteral("itemMenu"));
    QVERIFY(menu);
    QTRY_VERIFY(menu->property("opened").toBool());
    ui.shot(QStringLiteral("menu"));

    // Inside the window, its margins (DrawContextMenu's 8) included.
    QVERIFY(menu->property("height").toReal() <= kWindowHeight);
    auto* list = menu->property("contentItem").value<QQuickItem*>();
    QVERIFY(list);
    QVERIFY2(list->property("contentHeight").toReal() > list->height(),
             "the menu fits: nothing to scroll");
    QVERIFY(list->property("interactive").toBool());

    ui.drag(list, QPointF(0, -60));
    QTRY_VERIFY(list->property("contentY").toReal() > 0);
    ui.shot(QStringLiteral("scrolled"));
  }
};

QTEST_MAIN(TestUiItemMenu)
#include "tst_ui_itemmenu.moc"
