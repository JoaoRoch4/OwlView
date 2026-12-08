// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QLatin1String>
#include <QList>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "fileactions_stub.h"
#include "mediadb.h"
#include "medialist.h"
#include "medialists.h"
#include "playlistlibrary.h"
#include "playlistmodel.h"
#include "posttags.h"
#include "preferences.h"
#include "scenepreview_stub.h"
#include "uiharness.h"

namespace {

QUrl file(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral("/m/") + QLatin1String(name));
}

// The playlist drawer (PlaylistInfo.qml) over a playlist of a.mp4, b.mp4
// and d.mp4, with a database where a, b and c.mp4 (not in the list) have
// blue_eyes: the list's search counts its own media.
struct Scene {
  owl::core::Preferences prefs{nullptr};  // The app's singleton.
  QTemporaryDir data;
  owl::library::database::MediaDb db{data.path() + QStringLiteral("/media.db")};
  owl::library::playlist::PlaylistLibrary library;
  owl::library::MediaLists lists;
  owl::storage::FileActions actions;
  owl::media::thumbs::ScenePreview preview;
  UiHarness ui;  // After the C++ objects: its items go first.
  QQuickItem* drawer = nullptr;

  bool tag(const char* name, const QString& tag) {
    return db.putFileTags(file(name).toLocalFile(), 1,
                          QList<owl::library::post::PostTag>{{QString(), tag}});
  }

  bool open() {
    if (!tag("a.mp4", QStringLiteral("blue_eyes")) ||
        !tag("b.mp4", QStringLiteral("blue_eyes")) ||
        !tag("c.mp4", QStringLiteral("blue_eyes"))) {
      return false;
    }
    lists.classBegin();
    lists.setLibrary(&library);
    lists.componentComplete();
    library.at(0)->append({file("a.mp4"), file("b.mp4"), file("d.mp4")});
    lists.showTab(QStringLiteral("0"));
    drawer = ui.load(
        QStringLiteral("MediaPlayer"), QStringLiteral("PlaylistInfo"),
        {{QStringLiteral("list"), QVariant::fromValue(lists.shownList())},
         {QStringLiteral("lists"), QVariant::fromValue(&lists)},
         {QStringLiteral("preview"), QVariant::fromValue(&preview)},
         {QStringLiteral("fileActions"), QVariant::fromValue(&actions)},
         {QStringLiteral("headerHideAfter"), 600000},
         {QStringLiteral("open"), true}});
    if (!drawer || !QTest::qWaitFor([this] { return shows(2); })) return false;
    ui.tap(ui.find(QStringLiteral("headerSearch")));
    return QTest::qWaitFor([this] {
      QQuickItem* bar = field();
      return bar && bar->isVisible() && bar->hasActiveFocus();
    });
  }

  // Whether the list shows a tile at row.
  bool shows(int row) const {
    QQuickItem* tile = ui.find(QStringLiteral("tile") + QString::number(row));
    return tile && tile->isVisible();
  }

  QQuickItem* field() const {
    return ui.find(QStringLiteral("drawerSearchField"));
  }

  QQuickItem* hint(int index) const {
    QQuickItem* row = ui.find(QStringLiteral("tagHint-%1").arg(index));
    return row && row->isVisible() ? row : nullptr;
  }
  QString inHint(int index, const char* name) const {
    QQuickItem* row = hint(index);
    return row ? UiHarness::inside(row, QLatin1String(name))
                     ->property("text")
                     .toString()
               : QString();
  }
};

}  // namespace

// The playlist drawer's search by tags through the screen: the suggestions
// count the list's media, and a tap filters it.
class TestUiPlaylistSearch : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    QSettings().clear();
  }

  // "blu" in the list's search: "blue eyes", 2 (the list's a and b; the
  // database's 3 counts c too). A tap keeps a and b.
  void theHintsCountTheList() {
    Scene scene;
    QVERIFY(scene.open());
    scene.ui.type(QStringLiteral("blu"));
    QTRY_COMPARE(scene.inHint(0, "tagHintName"), QStringLiteral("blue eyes"));
    QCOMPARE(scene.inHint(0, "tagHintUses"), QStringLiteral("2"));
    scene.ui.tap(scene.hint(0));
    QCOMPARE(scene.field()->property("text").toString(),
             QStringLiteral("blue_eyes "));
    QTRY_VERIFY(!scene.shows(2));
    QTRY_VERIFY(scene.shows(0));
    QVERIFY(scene.shows(1));
  }
};

QTEST_MAIN(TestUiPlaylistSearch)
#include "tst_ui_playlistsearch.moc"
