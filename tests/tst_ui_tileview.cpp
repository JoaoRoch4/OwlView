// SPDX-License-Identifier: BSD-3-Clause

#include <QAbstractItemModel>
#include <QPointF>
#include <QQuickItem>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTest>

#include "preferences.h"
#include "tilelayout.h"
#include "ui/uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// A drawer's list (TileView) in the Masonry view, as the file browser lays
// one out: its tiles and its folders' bands, each named after its entry.
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    width: 360\n"
    "    height: 640\n"
    "    TileView {\n"
    "        id: view\n"
    "        objectName: \"tiles\"\n"
    "        anchors.fill: parent\n"
    "        layout: TileLayout {\n"
    "            objectName: \"layout\"\n"
    "            width: view.width\n"
    "            gap: 4\n"
    "            indent: 20\n"
    "        }\n"
    "        tileDelegate: Rectangle {\n"
    "            required property string name\n"
    "            required property int tileWidth\n"
    "            required property int tileHeight\n"
    "            objectName: \"tile_\" + name\n"
    "            width: tileWidth\n"
    "            height: tileHeight\n"
    "            color: \"#9E9E9E\"\n"
    "        }\n"
    "        headerDelegate: Rectangle {\n"
    "            required property string name\n"
    "            required property int tileWidth\n"
    "            required property int tileHeight\n"
    "            objectName: \"folder_\" + name\n"
    "            width: tileWidth\n"
    "            height: tileHeight\n"
    "            color: \"#424242\"\n"
    "        }\n"
    "    }\n"
    "}\n";

enum Role {
  kNameRole = Qt::UserRole + 1,
  kAspectRole,
  kIsFolderRole,
  kDepthRole,
};

// The file browser's shape: a name, the picture's aspect, whether it is a
// folder and how deep.
class Entries : public QStandardItemModel {
 public:
  QHash<int, QByteArray> roleNames() const override {
    return {{kNameRole, "name"},
            {kAspectRole, "aspect"},
            {kIsFolderRole, "isFolder"},
            {kDepthRole, "depth"}};
  }

  void add(const QString& name, double aspect, bool folder = false,
           int depth = 0) {
    auto* item = new QStandardItem;
    item->setData(name, kNameRole);
    item->setData(aspect, kAspectRole);
    item->setData(folder, kIsFolderRole);
    item->setData(depth, kDepthRole);
    appendRow(item);
  }
};

struct Scene {
  // The app's singleton, which the scroll bar reads (main()'s in the app).
  owl::core::Preferences prefs{nullptr};
  UiHarness ui;
  Entries entries;
  QQuickItem* root = nullptr;
  QObject* layout = nullptr;

  bool open() {
    root = ui.loadInline(kScene, {});
    if (!root) return false;
    layout = root->findChild<QObject*>(QStringLiteral("layout"));
    if (!layout) return false;
    return layout->setProperty(
        "model", QVariant::fromValue<QAbstractItemModel*>(&entries));
  }

  QRectF place(const QString& objectName) const {
    QQuickItem* item = ui.find(objectName);
    if (!item) return {};
    return item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
  }
};

}  // namespace

// The universal masonry on screen (the user's request of 2026-12-16: "aplica
// em tudo, inclusive nas playlists e no explorador de arquivos"): a drawer's
// list in columns, its folders bands across the whole width.
class TestUiTileView : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() { QSettings().clear(); }

  // Files lie in columns, each whole at its own shape; a folder cuts across
  // them at its depth's indent, and the files after it start again below.
  void foldersAreBandsAcrossTheColumns() {
    Scene scene;
    scene.entries.add(QStringLiteral("a"), 16.0 / 9);
    scene.entries.add(QStringLiteral("b"), 9.0 / 16);
    scene.entries.add(QStringLiteral("pics"), 1, true, 1);
    scene.entries.add(QStringLiteral("c"), 1);
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.ui.find(QStringLiteral("tile_c")));
    const QRectF a = scene.place(QStringLiteral("tile_a"));
    const QRectF b = scene.place(QStringLiteral("tile_b"));
    const QRectF band = scene.place(QStringLiteral("folder_pics"));
    const QRectF c = scene.place(QStringLiteral("tile_c"));
    QCOMPARE(a.top(), b.top());        // Side by side.
    QVERIFY(b.height() > a.height());  // Each at its own shape.
    QCOMPARE(band.left(), 20.0);       // Depth 1.
    QCOMPARE(band.right(), 360.0);
    QVERIFY(band.top() >= b.bottom());  // Under the tallest column.
    QVERIFY(c.top() >= band.bottom());
    QCOMPARE(c.left(), a.left());  // The columns start again.
    scene.ui.shot(QStringLiteral("folders"));
  }

  // The column count, from the view menu: one makes every file as wide as
  // the list, one under the other.
  void oneColumnStacksThem() {
    Scene scene;
    scene.entries.add(QStringLiteral("a"), 1);
    scene.entries.add(QStringLiteral("b"), 1);
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.ui.find(QStringLiteral("tile_b")));
    QCOMPARE(scene.place(QStringLiteral("tile_a")).top(),
             scene.place(QStringLiteral("tile_b")).top());
    scene.layout->setProperty("columns", 1);
    QTRY_VERIFY(scene.place(QStringLiteral("tile_b")).top() >
                scene.place(QStringLiteral("tile_a")).top());
    QCOMPARE(scene.place(QStringLiteral("tile_a")).width(), 360.0);
  }

  // A long list keeps only the tiles near the screen, and a scroll brings
  // the far ones in.
  void onlyTheTilesNearTheScreenAreMade() {
    Scene scene;
    for (int i = 0; i < 200; ++i) {
      scene.entries.add(QStringLiteral("f%1").arg(i), 1);
    }
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.ui.find(QStringLiteral("tile_f0")));
    QVERIFY(!scene.ui.find(QStringLiteral("tile_f199")));
    QQuickItem* tiles = scene.ui.find(QStringLiteral("tiles"));
    QTRY_VERIFY(tiles->property("contentHeight").toReal() >
                2 * tiles->height());
    tiles->setProperty("contentY", tiles->property("contentHeight").toReal() -
                                       tiles->height());
    QTRY_VERIFY(scene.ui.find(QStringLiteral("tile_f199")));
    QTRY_VERIFY(!scene.ui.find(QStringLiteral("tile_f0")));
  }

  // Another view and back (the view menu): the rows and the masonry change
  // with their own models, never one on the other's (the phone's log,
  // 2026-12-20: "Required property rowHeight was not initialized").
  void changingTheViewWarnsNothing() {
    QTest::failOnWarning(
        QRegularExpression(QStringLiteral("Required property")));
    Scene scene;
    scene.entries.add(QStringLiteral("a"), 1);
    scene.entries.add(QStringLiteral("b"), 1);
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.ui.find(QStringLiteral("tile_a")));
    // TileLayout::ViewMode: Double (rows), Masonry, Square (rows), Masonry.
    for (const int mode : {1, 0, 6, 0}) {
      QVERIFY(scene.layout->setProperty("mode", mode));
      QTRY_COMPARE(scene.layout->property("mode").toInt(), mode);
      QTRY_VERIFY(scene.ui.find(QStringLiteral("tile_a")));
    }
  }

  // A list the user doesn't order (the file browser's) has no drag: a hold
  // there starts nothing.
  void noDragOnAListNotOrdered() {
    Scene scene;
    scene.entries.add(QStringLiteral("a"), 1);
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.ui.find(QStringLiteral("tile_a")));
    QQuickItem* tiles = scene.ui.find(QStringLiteral("tiles"));
    bool held = true;
    QVERIFY(QMetaObject::invokeMethod(
        tiles, "hold", Q_RETURN_ARG(bool, held), Q_ARG(int, 0),
        Q_ARG(QQuickItem*, scene.ui.find(QStringLiteral("tile_a"))),
        Q_ARG(double, 0.0), Q_ARG(double, 0.0)));
    QVERIFY(!held);
  }
};

QTEST_MAIN(TestUiTileView)
#include "tst_ui_tileview.moc"
