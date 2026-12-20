// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QQmlEngine>
#include <QQuickAsyncImageProvider>
#include <QQuickImageResponse>
#include <QQuickItem>
#include <QSet>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTest>
#include <utility>

#include "uiharness.h"

// OnScreenImage (the user, 2026-12-14: "carrega só as thumbs visiveis",
// then "Aumenta a quantidade de thumbs carregadas carregar de uma vez só
// atrapalha"): a picture asked for only while it is inside the window or a
// screen from it, as the home screen's list lines and the downloads show
// their thumbnails.
namespace {

// A list of 200 lines of 40 dp down a 400 dp screen (long enough that the
// test's pushes never reach its end), kAhead + 1 more screens of them made
// ready below it (cacheBuffer), each picture never coming.
const QByteArray kList =
    "import QtQuick\n"
    "import Ui\n"
    "ListView {\n"
    "    objectName: \"list\"\n"
    "    width: 360\n"
    "    height: 400\n"
    "    cacheBuffer: height * 4\n"
    "    model: 200\n"
    "    delegate: Item {\n"
    "        required property int index\n"
    "        objectName: \"line\" + index\n"
    "        width: 360\n"
    "        height: 40\n"
    "        OnScreenImage {\n"
    "            width: 64\n"
    "            height: 36\n"
    "            picture: \"image://counted/\" + parent.index\n"
    "        }\n"
    "    }\n"
    "}\n";

constexpr int kLines = 200;  // The model's.
constexpr int kLine = 40;
constexpr int kScreen = 400;
// Screens each way that ask for their pictures (Config.thumbScreensAhead):
// a third since 2026-12-20 (the user: "carrega menos thumbnail ... só 1/4
// de página ou 1/3").
constexpr double kAhead = 1.0 / 3;

QStringList& calls() {
  static QStringList list;
  return list;
}

class CountedResponse : public QQuickImageResponse {
 public:
  explicit CountedResponse(QString line) : line_(std::move(line)) {}
  QQuickTextureFactory* textureFactory() const override { return nullptr; }
  void cancel() override {
    calls().append(QStringLiteral("drop ") + line_);
    emit finished();
  }

 private:
  QString line_;
};

class CountedProvider : public QQuickAsyncImageProvider {
 public:
  QQuickImageResponse* requestImageResponse(const QString& id,
                                            const QSize& /*size*/) override {
    calls().append(QStringLiteral("ask ") + id);
    return new CountedResponse(id);
  }
};

QSet<int> linesOf(const QString& call) {
  QSet<int> lines;
  for (const QString& line : std::as_const(calls())) {
    if (line.startsWith(call + u' '))
      lines.insert(line.section(u' ', 1).toInt());
  }
  return lines;
}

// The lines on screen or within kAhead screens of it, above or below.
QSet<int> nearScreen(qreal content_y) {
  QSet<int> lines;
  for (int line = 0;
       line < kLines && line * kLine < content_y + (kAhead + 1) * kScreen;
       ++line) {
    if ((line + 1) * kLine > content_y - (kAhead * kScreen))
      lines.insert(line);
  }
  return lines;
}

}  // namespace

class TestUiOnScreenImage : public QObject {
  Q_OBJECT

 private slots:
  void onlyLinesNearTheScreenAskForTheirPicture() {
    calls().clear();
    UiHarness ui(QSize(360, kScreen));
    ui.view().engine()->addImageProvider(QStringLiteral("counted"),
                                         new CountedProvider);
    QQuickItem* list = ui.loadInline(kList, {});
    QVERIFY(list);
    QTRY_VERIFY(ui.find(QStringLiteral("line45")));  // The buffer is made.
    QTRY_COMPARE(linesOf(QStringLiteral("ask")), nearScreen(0));
    QTest::qWait(300);  // Time for a further line to ask, if it would.
    QCOMPARE(linesOf(QStringLiteral("ask")), nearScreen(0));

    // Pushes, each resting before it lifts so the list doesn't fling on,
    // until line 0 is more than kAhead screens above.
    for (int push = 0; push < 8; ++push) {
      QQuickItem* const under = ui.find(
          QStringLiteral("line") +
          QString::number(
              static_cast<int>(list->property("contentY").toReal()) / kLine +
              3));
      QVERIFY(under);
      ui.press(under);
      ui.slide(QPointF(0, -230));
      ui.keep(300);
      ui.lift();
      QTRY_VERIFY(!list->property("moving").toBool());
    }
    const qreal content_y = list->property("contentY").toReal();
    QVERIFY2(content_y > kLine + kAhead * kScreen,
             qPrintable(QString::number(content_y)));
    // Short of the end: lines further than kAhead screens below exist to
    // not ask.
    QVERIFY2(content_y + (kAhead + 1) * kScreen < kLines * kLine,
             qPrintable(QString::number(content_y)));
    QTRY_VERIFY(linesOf(QStringLiteral("ask")).contains(nearScreen(content_y)));
    for (const int line : linesOf(QStringLiteral("ask"))) {
      QVERIFY2(line * kLine < content_y + (kAhead + 1) * kScreen,
               qPrintable(QString::number(line)));
    }
    // Line 0 went more than kAhead screens above still waiting: given up.
    QTRY_VERIFY(linesOf(QStringLiteral("drop")).contains(0));
  }
};

QTEST_MAIN(TestUiOnScreenImage)
#include "tst_ui_onscreenimage.moc"
