// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QDir>
#include <QPointF>
#include <QQmlProperty>
#include <QQuickItem>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "homefeed.h"
#include "medialists.h"
#include "playlistlibrary.h"
#include "preferences.h"
#include "uiharness.h"

namespace {

const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "HomePlaylists {\n"
    "    width: 360\n"
    "    height: 802\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};  // The app's singleton.
  owl::library::playlist::PlaylistLibrary library;
  owl::library::home::HomeFeed feed;
  owl::library::MediaLists lists;
  UiHarness ui;  // After the models: its items go first.

  Scene() {
    lists.classBegin();
    lists.setLibrary(&library);
    lists.componentComplete();
  }

  QQuickItem* open() {
    return ui.loadInline(
        kScene, {{QStringLiteral("library"), QVariant::fromValue(&library)},
                 {QStringLiteral("feed"), QVariant::fromValue(&feed)},
                 {QStringLiteral("lists"), QVariant::fromValue(&lists)}});
  }
  QQuickItem* row(const char* tab) const {
    return ui.find(QStringLiteral("fixed_") + QLatin1String(tab));
  }
};

QUrl mediaUrl(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral("/m/") + QLatin1String(name));
}

}  // namespace

// The home screen's Playlists (the user's request of 2026-11-18, from the
// prints of 08:15–08:22): the lists that are always there, 🕘 History,
// 🌐 Online and 📱 Device, above the playlists, as the drawer's tabs.
class TestUiHomePlaylists : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
  }

  // Each with its name and how many it holds, the playlists below them.
  void theFixedListsComeFirst() {
    Scene scene;
    scene.lists.record(mediaUrl("a.mp4"), {});
    scene.lists.record(mediaUrl("b.mp4"), {});
    QQuickItem* view = scene.open();
    QVERIFY(view);
    QTRY_VERIFY(scene.row("history") && scene.row("online") &&
                scene.row("device"));
    QQuickItem* history = scene.row("history");
    QQuickItem* online = scene.row("online");
    QQuickItem* device = scene.row("device");
    QVERIFY(history->isVisible());
    QCOMPARE(history->property("title").toString(), QStringLiteral("History"));
    QCOMPARE(history->property("summary").toString(),
             QStringLiteral("2 items"));
    QCOMPARE(online->property("summary").toString(), QStringLiteral("0 items"));
    // In the drawer's order, top to bottom, above the first playlist.
    const auto top = [&view](QQuickItem* item) {
      return item->mapToItem(view, QPointF(0, 0)).y();
    };
    QVERIFY(top(history) < top(online));
    QVERIFY(top(online) < top(device));
    QTRY_VERIFY(scene.ui.find(QStringLiteral("playlistRow0")));
    QVERIFY(top(device) < top(scene.ui.find(QStringLiteral("playlistRow0"))));
    scene.ui.shot(QStringLiteral("fixed"));
  }

  // `blur on` blurs the playlists' covers too (the user, 2026-12-26).
  void theCoversBlur() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.ui.find(QStringLiteral("playlistRow0")));
    QQuickItem* cover =
        UiHarness::inside(scene.ui.find(QStringLiteral("playlistRow0")),
                          QStringLiteral("thumbBlur"));
    QVERIFY(cover);
    const auto blurred = [cover] {
      return QQmlProperty::read(cover, QStringLiteral("layer.enabled"))
          .toBool();
    };
    QVERIFY(!blurred());
    scene.prefs.setBlurThumbs(true);
    QVERIFY(blurred());
    scene.prefs.setBlurThumbs(false);
    QVERIFY(!blurred());
  }

  // A tap opens that list in the playlist drawer (Main.qml shows its tab).
  void aTapOpensTheList() {
    Scene scene;
    QQuickItem* view = scene.open();
    QVERIFY(view);
    QSignalSpy opened(view, SIGNAL(listOpened(QString)));
    QTRY_VERIFY(scene.row("online"));
    scene.ui.tap(scene.row("online"));
    QTRY_COMPARE(opened.count(), 1);
    QCOMPARE(opened.at(0).at(0).toString(), QStringLiteral("online"));
  }
};

QTEST_MAIN(TestUiHomePlaylists)
#include "tst_ui_homeplaylists.moc"
