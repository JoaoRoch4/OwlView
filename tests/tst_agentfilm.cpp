// SPDX-License-Identifier: BSD-3-Clause

#include <QColor>
#include <QImage>
#include <QList>
#include <QSize>
#include <QTest>

#include "agentwindow.h"
#include "owl/external/qt/agent/film.h"

using owl::external::qt::agent::Camera;
using owl::external::qt::agent::composeFilm;
using owl::external::qt::agent::Frame;
using owl::external::qt::agent::png;

namespace {

const QByteArray kStatic =
    "import QtQuick\n"
    "Rectangle { color: 'teal' }\n";

// A color that changes every 100 ms.
const QByteArray kBlinking =
    "import QtQuick\n"
    "Rectangle {\n"
    "  id: root; property int n: 0\n"
    "  color: n % 2 ? 'black' : 'white'\n"
    "  Timer { interval: 100; running: true; repeat: true;"
    " onTriggered: root.n++ }\n"
    "}\n";

QColor colorOf(int index) { return QColor::fromHsv(index * 50, 255, 255); }

}  // namespace

// owl::qt-agent's shot and film (owl-stl, src/external/qt/agent/film.cpp):
// what an agent sees of the window
// (owl-stl's docs/superpowers/plans/2026-12-27-owl-agent.md, Task 8).
class TestAgentFilm : public QObject {
  Q_OBJECT

 private slots:
  void aShotIsTheLogicalSize() {
    AgentWindow window(kStatic);
    QVERIFY(window.loaded() && window.exposed());
    Camera camera(window.view());
    QList<Frame> frames;
    bool came = false;
    connect(&camera, &Camera::taken, this, [&](const QList<Frame>& taken) {
      frames = taken;
      came = true;
    });
    QVERIFY(camera.take(1, 0));
    QTRY_VERIFY(came);
    QCOMPARE(frames.size(), qsizetype{1});
    QCOMPARE(frames.at(0).image.size(), QSize(360, 640));
  }

  void aFilmsFrames() {
    AgentWindow window(kBlinking);
    QVERIFY(window.loaded() && window.exposed());
    Camera camera(window.view());
    QList<Frame> frames;
    bool came = false;
    connect(&camera, &Camera::taken, this, [&](const QList<Frame>& taken) {
      frames = taken;
      came = true;
    });
    QVERIFY(camera.take(3, 200));
    QVERIFY(!camera.take(1, 0));
    QTRY_VERIFY_WITH_TIMEOUT(came, 3000);
    QCOMPARE(frames.size(), qsizetype{3});
    for (int i = 0; i < 3; ++i) {
      QVERIFY2(qAbs(frames.at(i).atMs - i * 200) <= 80,
               qPrintable(QString::number(frames.at(i).atMs)));
    }
  }

  void composeLaysOutRows() {
    QList<Frame> frames;
    for (int i = 0; i < 6; ++i) {
      QImage image(100, 50, QImage::Format_RGB32);
      image.fill(colorOf(i));
      frames.append(Frame{image, i * 400});
    }
    const QImage film = composeFilm(frames);
    QCOMPARE(film.width(), 400);
    QVERIFY(film.height() > 100);
    const int row = film.height() / 2;
    QCOMPARE(film.pixel(50, 25), colorOf(0).rgb());
    QCOMPARE(film.pixel(350, 25), colorOf(3).rgb());
    QCOMPARE(film.pixel(150, row + 25), colorOf(5).rgb());
  }

  void pngRoundTrips() {
    QImage image(31, 17, QImage::Format_RGB32);
    image.fill(Qt::red);
    const QImage back = QImage::fromData(png(image), "PNG");
    QCOMPARE(back.size(), image.size());
  }
};

QTEST_MAIN(TestAgentFilm)
#include "tst_agentfilm.moc"
