// SPDX-License-Identifier: BSD-3-Clause

#include <QColor>
#include <QImage>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickView>
#include <QSignalSpy>
#include <QTest>
#include <QUrl>
#include <memory>

#include "liftedframes.h"

using owl::media::thumbs::LiftedFrames;

namespace {

const QUrl kOne(QStringLiteral("file:///m/1.mp4"));
const QUrl kTwo(QStringLiteral("file:///m/2.mp4"));

/** A window with a picture (a red square, for the video) and an Image. */
struct Scene {
  QQuickView view;
  QQuickItem* square = nullptr;
  QQuickItem* image = nullptr;

  bool open() {
    QQmlComponent component(view.engine());
    component.setData(
        "import QtQuick\n"
        "Item {\n"
        "    width: 200; height: 100\n"
        "    Rectangle { objectName: \"square\"; width: 100; height: 100\n"
        "        color: \"#ff0000\" }\n"
        "    Image { objectName: \"image\"; x: 100; width: 100; height: 100 }\n"
        "}\n",
        QUrl());
    auto* root = qobject_cast<QQuickItem*>(component.create());
    if (root == nullptr) return false;
    view.setColor(Qt::black);
    view.setContent(QUrl(), nullptr, root);
    view.resize(200, 100);
    view.show();
    square = root->findChild<QQuickItem*>(QStringLiteral("square"));
    image = root->findChild<QQuickItem*>(QStringLiteral("image"));
    return QTest::qWaitForWindowExposed(&view) && square && image;
  }
};

}  // namespace

// The last picture of a held thumbnail's video (the Image Board Helper's
// cover on the frame where the finger lifted, 2026-12-24).
class TestLiftedFrames : public QObject {
  Q_OBJECT

 private slots:
  // What the item showed stays, with the item gone, and an Image shows it.
  void thePictureOutlivesItsItem() {
    Scene scene;
    QVERIFY(scene.open());
    LiftedFrames frames;
    QSignalSpy settled(&frames, &LiftedFrames::settled);
    frames.take(scene.square, kOne);
    QVERIFY(frames.taking());
    QVERIFY(frames.of(kOne).isEmpty());
    QTRY_COMPARE(settled.size(), 1);
    QVERIFY(!frames.taking());
    delete scene.square;
    QVERIFY(!frames.of(kOne).isEmpty());
    QVERIFY(frames.of(kTwo).isEmpty());
    scene.image->setProperty("source", frames.of(kOne));
    QTRY_COMPARE(scene.image->property("status").toInt(), 1);  // Image.Ready
    const QImage shot = scene.view.grabWindow();
    const double ratio = shot.width() / 200.0;
    QCOMPARE(shot.pixelColor(static_cast<int>(150 * ratio),
                             static_cast<int>(50 * ratio)),
             QColor(Qt::red));
    QCOMPARE(frames.sources(), QList<QUrl>{kOne});
    frames.drop(kOne);
    QVERIFY(frames.of(kOne).isEmpty());
  }

  // Nothing to draw, or a window that draws no more: settled() all the same,
  // so the preview always ends.
  void itAlwaysSettles() {
    LiftedFrames frames;
    QSignalSpy settled(&frames, &LiftedFrames::settled);
    frames.take(nullptr, kOne);
    QCOMPARE(settled.size(), 0);  // Never from inside take().
    QTRY_COMPARE(settled.size(), 1);
    Scene scene;
    QVERIFY(scene.open());
    scene.view.hide();
    frames.take(scene.square, kOne);
    QTRY_COMPARE(settled.size(), 2);
    QVERIFY(!frames.taking());
  }

  // Another preview begins: the picture under way is nobody's, and doesn't
  // end the new one.
  void anAbandonedOneSaysNothing() {
    Scene scene;
    QVERIFY(scene.open());
    LiftedFrames frames;
    QSignalSpy settled(&frames, &LiftedFrames::settled);
    frames.take(scene.square, kOne);
    frames.abandon();
    QVERIFY(!frames.taking());
    QTest::qWait(2 * LiftedFrames::kWaitMs);
    QCOMPARE(settled.size(), 0);
    QVERIFY(frames.of(kOne).isEmpty());
  }
};

QTEST_MAIN(TestLiftedFrames)

#include "tst_liftedframes.moc"
