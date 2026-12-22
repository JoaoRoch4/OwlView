// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QList>
#include <QQuickItem>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "neighbours.h"
#include "playlistmodel.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The player's frame (StagePicture, as VideoStage's) and its Preloader,
// both the frame's size, as in VideoStage.
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    id: root\n"
    "    required property Neighbours around\n"
    "    property url shown\n"
    "    width: 360\n"
    "    height: 802\n"
    "    StagePicture {\n"
    "        objectName: \"stage\"\n"
    "        anchors.fill: parent\n"
    "        source: root.shown\n"
    "    }\n"
    "    Preloader {\n"
    "        anchors.fill: parent\n"
    "        neighbours: root.around\n"
    "    }\n"
    "}\n";

// A camera-sized picture: decoding it takes a while, so a frame that had to
// decode it would show nothing for a moment.
QUrl makePicture(const QTemporaryDir& dir, const QString& name, QColor color) {
  QImage image(QSize(1500, 2000), QImage::Format_RGB32);
  image.fill(color);
  const QString path = dir.filePath(name);
  image.save(path);
  return QUrl::fromLocalFile(path);
}

int statusOf(QQuickItem* image) { return image->property("status").toInt(); }

constexpr int kReady = 1;    // Image.Ready
constexpr int kLoading = 2;  // Image.Loading

}  // namespace

// A swipe in the viewer (the user, 2026-12-20: "já pré-carrega a próxima
// imagem ou vídeo para ela não ficar piscando quando você dá swipe"): the
// next picture is decoded while the current one shows, and the frame shows
// it in the same frame as the swipe.
class TestUiPreload : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theNextPictureIsReadyAtTheSwipe() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QList<QUrl> pictures = {
        makePicture(dir, QStringLiteral("a.png"), Qt::red),
        makePicture(dir, QStringLiteral("b.png"), Qt::green),
        makePicture(dir, QStringLiteral("c.png"), Qt::blue),
        makePicture(dir, QStringLiteral("d.png"), Qt::yellow)};
    owl::library::playlist::PlaylistModel queue;
    queue.clear();
    queue.append(pictures);
    queue.setCurrentIndex(1);
    owl::media::playback::Neighbours around;
    around.setQueue(&queue);

    UiHarness ui;
    QQuickItem* root = ui.loadInline(
        kScene, {{QStringLiteral("around"), QVariant::fromValue(&around)}});
    QVERIFY(root);
    root->setProperty("shown", pictures.at(1));
    QQuickItem* stage = ui.find(QStringLiteral("stage"));
    QVERIFY(stage);
    QTRY_COMPARE(statusOf(stage), kReady);
    QQuickItem* next = ui.find(QStringLiteral("nextPicture"));
    QQuickItem* previous = ui.find(QStringLiteral("previousPicture"));
    QVERIFY(next && previous);
    QTRY_COMPARE(statusOf(next), kReady);
    QTRY_COMPARE(statusOf(previous), kReady);

    // The swipe: the next picture at once.
    queue.setCurrentIndex(2);
    root->setProperty("shown", pictures.at(2));
    QCOMPARE(statusOf(stage), kReady);

    // One not warmed up (two away) still decodes: what the test tells apart.
    root->setProperty("shown", pictures.at(0));
    QCOMPARE(statusOf(stage), kLoading);
    QTRY_COMPARE(statusOf(stage), kReady);
    root->setProperty("shown", pictures.at(2));
    // And the neighbours moved on: d next, b before.
    QTRY_COMPARE(statusOf(next), kReady);
    QCOMPARE(next->property("source").toUrl(), pictures.at(3));
    root->setProperty("shown", pictures.at(3));
    QCOMPARE(statusOf(stage), kReady);
  }
};

QTEST_MAIN(TestUiPreload)
#include "tst_ui_preload.moc"
