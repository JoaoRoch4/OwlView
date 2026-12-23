// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QPainter>
#include <QQuickItem>
#include <QSize>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "homeitems.h"
#include "longpicture.h"
#include "mediakind.h"
#include "preferences.h"
#include "resourceaddresses.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// A masonry tile in a list a phone's width wide and 400 dp tall: its
// height the picture's shape at its width, as MasonryLayout gives it.
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Flickable {\n"
    "    id: list\n"
    "    objectName: \"list\"\n"
    "    required property homeItem picture\n"
    "    width: 360\n"
    "    height: 400\n"
    "    contentHeight: tile.height\n"
    "    HomeMasonryTile {\n"
    "        id: tile\n"
    "        objectName: \"tile\"\n"
    "        width: 180\n"
    "        height: 180 / list.picture.aspect\n"
    "        item: list.picture\n"
    "    }\n"
    "}\n";

constexpr int kTileWidth = 180;
constexpr int kStrip = 256;

// A picture of size on disk, striped so a strip of it is never blank.
QUrl makePicture(const QTemporaryDir& dir, QSize size) {
  QImage image(size, QImage::Format_RGB32);
  QPainter painter(&image);
  for (int y = 0; y < size.height(); y += 20)
    painter.fillRect(0, y, size.width(), 20,
                     (y / 20) % 2 != 0 ? QColor(Qt::darkBlue) : Qt::white);
  painter.end();
  const QString path = dir.filePath(QStringLiteral("long.png"));
  image.save(path);
  return QUrl::fromLocalFile(path);
}

owl::library::home::HomeItem pictureItem(const QUrl& source, QSize size) {
  owl::library::home::HomeItem item;
  item.source = source;
  item.name = QStringLiteral("long.png");
  item.kind = owl::media::formats::ItemKind::Image;
  item.aspect = static_cast<double>(size.width()) / size.height();
  return item;
}

}  // namespace

// A comic in the masonry (the user, 2026-12-20: "Deixa nitido no mosaico",
// "Igual no ibh"): a picture twice as tall as wide or more shows its file
// at the tile's width in pixels, in blocks of 256 rows (StripReader,
// 2026-12-20: "faz um leitor em c++ que constroi em blocos de 256") asked
// only near the screen, as the Image Board Helper's feed shows a comic's
// sample at the column's width; its thumbnail page, sized by the long side,
// would be a few dozen pixels wide.
class TestUiLongPicture : public QObject {
  Q_OBJECT

  // The Preferences the QML reads (a singleton made from this one).
  owl::core::Preferences prefs_{nullptr};

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theRuleIsTheReadersOne() {
    static_assert(owl::media::playback::isLongAspect(0.5));
    static_assert(!owl::media::playback::isLongAspect(0.51));
    static_assert(!owl::media::playback::isLongAspect(0));
    owl::library::home::HomeItem item;
    item.kind = owl::media::formats::ItemKind::Image;
    item.aspect = 0.05;
    QVERIFY(item.longPicture());
    item.kind = owl::media::formats::ItemKind::Video;
    QVERIFY(!item.longPicture());
  }

  void aComicShowsInStripsNearTheScreen() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QSize size(200, 4000);
    const QUrl source = makePicture(dir, size);
    UiHarness ui(QSize(360, 400));
    QQuickItem* list = ui.loadInline(
        kScene, {{QStringLiteral("picture"),
                  QVariant::fromValue(pictureItem(source, size))}});
    QVERIFY(list);
    QTRY_VERIFY(ui.find(QStringLiteral("longPicture")));
    // 180 px wide, 3600 rows: 15 blocks of 256 at most (the last 16 rows).
    QTRY_VERIFY(ui.find(QStringLiteral("longStrip14")));
    QVERIFY(!ui.find(QStringLiteral("longStrip15")));
    QQuickItem* first = ui.find(QStringLiteral("longStrip0"));
    QQuickItem* last = ui.find(QStringLiteral("longStrip14"));
    QVERIFY(first);
    QVERIFY(last);
    // 256 rows of the picture at the tile's pixels each, read by the
    // strip reader (DPR 1).
    QCOMPARE(first->height(), kStrip / ui.view().devicePixelRatio());
    QTRY_COMPARE(first->property("status").toInt(), 1);  // Image.Ready
    QVERIFY(first->property("source").toUrl().toString().startsWith(
        QStringLiteral(OWL_STRIP_URL)));
    QCOMPARE(first->implicitWidth(), qreal{kTileWidth});
    QCOMPARE(first->implicitHeight(), qreal{kStrip});
    // The last block, 3584 dp down: far past a third of a screen (DPR 1).
    QTest::qWait(300);
    QVERIFY(last->property("source").toUrl().isEmpty());

    // Scrolled to its foot: the last block comes, the first (more than a
    // screen above) is let go.
    list->setProperty("contentY", 3200);
    QTRY_COMPARE(last->property("status").toInt(), 1);
    QTRY_VERIFY(first->property("source").toUrl().isEmpty());

    // The eighth block ends 2048 dp down. From the foot (1152 dp above the
    // screen, past the keep margin) it was let go; at 2300 (252 dp above:
    // past a third of a screen, within one) it is not asked again.
    QQuickItem* second = ui.find(QStringLiteral("longStrip7"));
    QVERIFY(second);
    QTRY_VERIFY(second->property("source").toUrl().isEmpty());
    list->setProperty("contentY", 2300);
    QTest::qWait(300);
    QVERIFY(second->property("source").toUrl().isEmpty());
    // Seen again, it comes; then back and forth between seen and 252 dp
    // away, it stays: no block is asked over and over.
    for (int round = 0; round < 4; ++round) {
      list->setProperty("contentY", round % 2 == 0 ? 1900 : 2300);
      if (round == 0) QTRY_COMPARE(second->property("status").toInt(), 1);
      QTest::qWait(250);
      QVERIFY(!second->property("source").toUrl().isEmpty());
    }
  }

  void aPictureOfUsualShapeHasNoStrips() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QSize size(400, 300);
    const QUrl source = makePicture(dir, size);
    UiHarness ui(QSize(360, 400));
    QVERIFY(ui.loadInline(kScene,
                          {{QStringLiteral("picture"),
                            QVariant::fromValue(pictureItem(source, size))}}));
    QTRY_VERIFY(ui.find(QStringLiteral("tile")));
    QTest::qWait(200);
    QVERIFY(!ui.find(QStringLiteral("longStrip0")));
  }
};

QTEST_MAIN(TestUiLongPicture)
#include "tst_ui_longpicture.moc"
