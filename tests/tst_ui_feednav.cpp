// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QLatin1String>
#include <QList>
#include <QQuickItem>
#include <QSettings>
#include <QSize>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariant>
#include <algorithm>

#include "homefeed.h"
#include "homeitems.h"
#include "homestream.h"
#include "mediakind.h"
#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The home screen's masonry in a phone's size, its column count set by the
// test (HomeFeed.masonryColumns in the app).
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "HomeMasonry {\n"
    "    objectName: \"masonry\"\n"
    "    width: 360\n"
    "    height: 802\n"
    "    fixedColumns: 1\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};
  owl::library::home::HomeFeed feed;
  owl::library::home::HomeStream stream;
  UiHarness ui;
  QQuickItem* root = nullptr;

  bool open() {
    root = ui.loadInline(
        kScene, {{QStringLiteral("feed"), QVariant::fromValue(&feed)},
                 {QStringLiteral("stream"), QVariant::fromValue(&stream)}});
    return root != nullptr;
  }
  // The visible tiles, top to bottom.
  QList<QQuickItem*> tiles() const {
    QList<QQuickItem*> found;
    collect(root, found);
    std::ranges::sort(found, [](const QQuickItem* a, const QQuickItem* b) {
      return a->y() != b->y() ? a->y() < b->y() : a->x() < b->x();
    });
    return found;
  }
  static void collect(QQuickItem* item, QList<QQuickItem*>& found) {
    const QList<QQuickItem*> children = item->childItems();
    for (QQuickItem* child : children) {
      if (child->objectName() == QLatin1String("masonryTile") &&
          child->isVisible()) {
        found.append(child);
      }
      collect(child, found);
    }
  }
  static QQuickItem* originalOf(QQuickItem* tile) {
    return tile->findChild<QQuickItem*>(QStringLiteral("originalPicture"));
  }
};

// count media of kind at path, of the shape aspect.
QList<owl::library::home::HomeItem> media(
    int count, const QString& path, double aspect,
    owl::media::formats::ItemKind::Kind kind) {
  QList<owl::library::home::HomeItem> items;
  for (int n = 0; n < count; ++n) {
    owl::library::home::HomeItem item;
    item.source = QUrl::fromLocalFile(path);
    item.name = QStringLiteral("%1").arg(n);
    item.aspect = aspect;
    item.kind = kind;
    items.append(item);
  }
  return items;
}

}  // namespace

// The one-column feed (2026-12-15): images at full resolution, and the
// Image Board Helper's buttons, ⤒ ‹ › ⤓.
class TestUiFeedNav : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // Only with one column.
  void onlyWithOneColumn() {
    Scene scene;
    scene.stream.setItems(media(3, QStringLiteral("/m/a.mp4"), 0.5,
                                owl::media::formats::ItemKind::Video));
    QVERIFY(scene.open());
    QQuickItem* nav = scene.ui.find(QStringLiteral("feedNav"));
    QVERIFY(nav);
    QTRY_VERIFY(nav->isVisible());
    scene.ui.shot(QStringLiteral("feed-nav"));
    scene.root->setProperty("fixedColumns", 2);
    QTRY_VERIFY(!nav->isVisible());
    scene.root->setProperty("fixedColumns", 0);
    QVERIFY(!nav->isVisible());
  }

  // Home's lists open with their first line clear of the top line floating
  // over them (the user, 2026-12-24: "Corrige o título escondido na Home").
  void opensClearOfTheTopLine_data() {
    QTest::addColumn<QByteArray>("type");
    QTest::newRow("masonry") << QByteArray("HomeMasonry");
    QTest::newRow("grid") << QByteArray("HomeGrid");
  }
  void opensClearOfTheTopLine() {
    QFETCH(const QByteArray, type);
    owl::core::Preferences prefs{nullptr};
    owl::library::home::HomeFeed feed;
    owl::library::home::HomeStream stream;
    stream.setItems(media(40, QStringLiteral("/m/a.mp4"), 1.0,
                          owl::media::formats::ItemKind::Video));
    UiHarness ui;
    QQuickItem* list = ui.loadInline(
        "import QtQuick\nimport Ui\n" + type +
            " {\n    width: 360\n    height: 802\n    topInset: 56\n}\n",
        {{QStringLiteral("feed"), QVariant::fromValue(&feed)},
         {QStringLiteral("stream"), QVariant::fromValue(&stream)}});
    QVERIFY(list);
    const auto from_top = [list] {
      return list->property("contentY").toReal() -
             list->property("originY").toReal();
    };
    QTRY_COMPARE(from_top(), -56.0);
    // The top line goes, and comes back.
    list->setProperty("topInset", 0);
    QTRY_COMPARE(from_top(), 0.0);
    list->setProperty("topInset", 56);
    QTRY_COMPARE(from_top(), -56.0);
  }

  // › to the start of the next post, ‹ back; ⤓ the end, ⤒ the top.
  void nextAndPrevious() {
    Scene scene;
    // Tall pictures: 360 wide, 720 tall each, 6 between.
    scene.stream.setItems(media(4, QStringLiteral("/m/a.mp4"), 0.5,
                                owl::media::formats::ItemKind::Video));
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.tiles().size() >= 2);
    const qreal second = scene.tiles().at(1)->y();
    QVERIFY(second > 600);
    const auto contentY = [&scene] {
      return scene.root->property("contentY").toReal();
    };
    // The header above the tiles: the tiles' y in the content.
    const qreal header =
        scene.tiles()
            .at(0)
            ->mapToItem(
                scene.root->property("contentItem").value<QQuickItem*>(), 0, 0)
            .y();
    // At the top the first post starts below the edge (the top line is
    // above it): › goes to it first.
    scene.ui.tap(scene.ui.find(QStringLiteral("navNext")));
    QTRY_COMPARE(contentY(), header);
    scene.ui.tap(scene.ui.find(QStringLiteral("navNext")));
    QTRY_COMPARE(contentY(), header + second);
    scene.ui.tap(scene.ui.find(QStringLiteral("navNext")));
    QTRY_VERIFY(contentY() > header + second);
    scene.ui.tap(scene.ui.find(QStringLiteral("navPrev")));
    QTRY_COMPARE(contentY(), header + second);
    // Inside a post, ‹ goes to its own start.
    scene.root->setProperty("contentY", header + second + 200);
    scene.ui.tap(scene.ui.find(QStringLiteral("navPrev")));
    QTRY_COMPARE(contentY(), header + second);
    scene.ui.tap(scene.ui.find(QStringLiteral("navTop")));
    QTRY_COMPARE(contentY(), 0.0);
    scene.ui.tap(scene.ui.find(QStringLiteral("navBottom")));
    QTRY_COMPARE(contentY(), scene.root->property("contentHeight").toReal() -
                                 scene.root->height());
  }

  // With one column an image is its file at full size; with two, only the
  // thumbnail.
  void originalWithOneColumn() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("big.png"));
    QImage picture(1200, 800, QImage::Format_RGB32);
    picture.fill(QColor(0x30, 0x60, 0x90));
    QVERIFY(picture.save(path));
    Scene scene;
    scene.stream.setItems(
        media(2, path, 1.5, owl::media::formats::ItemKind::Image));
    QVERIFY(scene.open());
    QTRY_VERIFY(!scene.tiles().isEmpty());
    QQuickItem* full = Scene::originalOf(scene.tiles().constFirst());
    QVERIFY(full);
    QTRY_COMPARE(full->property("sourceSize").toSize(), QSize(1200, 800));
    QTRY_VERIFY(full->isVisible());
    scene.ui.shot(QStringLiteral("original"));
    scene.root->setProperty("fixedColumns", 2);
    QTRY_VERIFY(!scene.tiles().isEmpty());
    QQuickItem* two = Scene::originalOf(scene.tiles().constFirst());
    QVERIFY(two);
    QTRY_VERIFY(two->property("source").toUrl().isEmpty());
  }

  // On its side, Auto shows each image whole, at the screen's width, from
  // its file; Two columns, set in the menu, still shows two (the user,
  // 2026-12-16: "Põe na horizontal a imagem inteira, ampliando. Aí 2
  // colunas, se você setar 2 colunas").
  void onItsSideAutoShowsTheWholeImage() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("wide.png"));
    QImage picture(1200, 800, QImage::Format_RGB32);
    picture.fill(QColor(0x90, 0x60, 0x30));
    QVERIFY(picture.save(path));
    Scene scene;
    scene.ui.view().resize(802, 360);
    scene.stream.setItems(
        media(3, path, 1.5, owl::media::formats::ItemKind::Image));
    QVERIFY(scene.open());
    scene.root->setProperty("width", 802);
    scene.root->setProperty("height", 360);
    scene.root->setProperty("fixedColumns", 0);
    QTRY_VERIFY(!scene.tiles().isEmpty());
    QTRY_COMPARE(scene.tiles().constFirst()->width(), 802.0);
    QCOMPARE(scene.tiles().constFirst()->height(), 802.0 / 1.5);
    QQuickItem* full = Scene::originalOf(scene.tiles().constFirst());
    QVERIFY(full);
    QTRY_COMPARE(full->property("sourceSize").toSize(), QSize(1200, 800));
    QTRY_VERIFY(full->isVisible());
    scene.ui.shot(QStringLiteral("auto-on-its-side"));
    scene.root->setProperty("fixedColumns", 2);
    QTRY_VERIFY(scene.tiles().size() >= 2);
    QTRY_COMPARE(scene.tiles().constFirst()->width(), (802.0 - 6) / 2);
    QCOMPARE(scene.tiles().at(1)->y(), scene.tiles().constFirst()->y());
    scene.ui.shot(QStringLiteral("two-on-its-side"));
  }

  // A video keeps its thumbnail.
  void videoKeepsThumbnail() {
    Scene scene;
    scene.stream.setItems(media(2, QStringLiteral("/m/clip.mp4"), 16.0 / 9,
                                owl::media::formats::ItemKind::Video));
    QVERIFY(scene.open());
    QTRY_VERIFY(!scene.tiles().isEmpty());
    QQuickItem* full = Scene::originalOf(scene.tiles().constFirst());
    QVERIFY(full);
    QVERIFY(full->property("source").toUrl().isEmpty());
    QVERIFY(!full->isVisible());
  }

  // Every other long list: the two ends, side by side, while the finger
  // scrolls it and a moment after (AutorTodo: "botão para baixo e para o
  // topo"). One column has its own buttons.
  void aLongListsEnds() {
    Scene scene;
    scene.stream.setItems(media(80, QStringLiteral("/m/none.mp4"), 1.0,
                                owl::media::formats::ItemKind::Video));
    QVERIFY(scene.open());
    QVERIFY(scene.root->setProperty("fixedColumns", 2));
    QQuickItem* ends = scene.ui.find(QStringLiteral("scrollEnds"));
    QVERIFY(ends);
    QTRY_VERIFY(scene.root->property("contentHeight").toReal() >
                2.5 * scene.root->height());
    QVERIFY(!ends->isVisible());  // At rest.
    scene.ui.drag(scene.root, QPointF(0, -300));
    QTRY_VERIFY(ends->isVisible());
    QQuickItem* down = scene.ui.find(QStringLiteral("scrollToEnd"));
    QQuickItem* up = scene.ui.find(QStringLiteral("scrollToTop"));
    QVERIFY(down && up);
    QVERIFY(down->mapToScene(QPointF()).x() < up->mapToScene(QPointF()).x());
    QTRY_VERIFY(!scene.root->property("moving").toBool());
    scene.ui.shot(QStringLiteral("ends"));
    scene.ui.tap(down);
    // Every page brought, and its last row on screen.
    QTRY_VERIFY(!scene.stream.hasMore());
    QTRY_VERIFY(scene.root->property("atYEnd").toBool());
    QVERIFY(ends->isVisible());
    scene.ui.tap(up);
    QTRY_VERIFY(scene.root->property("atYBeginning").toBool());
    QTRY_VERIFY(!ends->isVisible());
    // One column: FeedNav alone.
    QVERIFY(scene.root->setProperty("fixedColumns", 1));
    scene.ui.drag(scene.root, QPointF(0, -300));
    QTRY_VERIFY(scene.root->property("contentY").toReal() > 100);
    QVERIFY(!ends->isVisible());
  }
};

QTEST_MAIN(TestUiFeedNav)
#include "tst_ui_feednav.moc"
