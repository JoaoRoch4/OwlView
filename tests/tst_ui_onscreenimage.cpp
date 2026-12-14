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

// OnScreenImage (the user, 2026-12-14: "carrega só as thumbs visiveis"): a
// picture asked for only while it is inside the window, as the home
// screen's list lines and the downloads show their thumbnails.
namespace {

// A list of 40 dp lines down a 400 dp screen, one more screen of them made
// ready below it (cacheBuffer), each picture never coming.
const QByteArray kList =
    "import QtQuick\n"
    "import MediaPlayer\n"
    "ListView {\n"
    "    objectName: \"list\"\n"
    "    width: 360\n"
    "    height: 400\n"
    "    cacheBuffer: height\n"
    "    model: 40\n"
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

constexpr int kLine = 40;
constexpr int kScreen = 400;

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
    if (line.startsWith(call + u' ')) lines.insert(line.section(u' ', 1).toInt());
  }
  return lines;
}

QSet<int> onScreen(qreal content_y) {
  QSet<int> lines;
  for (int line = 0; line * kLine < content_y + kScreen; ++line) {
    if ((line + 1) * kLine > content_y) lines.insert(line);
  }
  return lines;
}

}  // namespace

class TestUiOnScreenImage : public QObject {
  Q_OBJECT

 private slots:
  void onlyLinesOnScreenAskForTheirPicture() {
    calls().clear();
    UiHarness ui(QSize(360, kScreen));
    ui.view().engine()->addImageProvider(QStringLiteral("counted"),
                                         new CountedProvider);
    QQuickItem* list = ui.loadInline(kList, {});
    QVERIFY(list);
    QTRY_VERIFY(ui.find(QStringLiteral("line15")));  // The buffer is made.
    QTRY_COMPARE(linesOf(QStringLiteral("ask")), onScreen(0));
    QTest::qWait(300);  // Time for a buffered line to ask, if it would.
    QCOMPARE(linesOf(QStringLiteral("ask")), onScreen(0));

    ui.press(ui.find(QStringLiteral("line3")));
    ui.slide(QPointF(0, -230));
    ui.keep(300);
    ui.lift();
    QTRY_VERIFY(!list->property("moving").toBool());
    const qreal content_y = list->property("contentY").toReal();
    QVERIFY2(content_y >= kLine * 3, qPrintable(QString::number(content_y)));
    QTRY_VERIFY(linesOf(QStringLiteral("ask")).contains(onScreen(content_y)));
    for (const int line : linesOf(QStringLiteral("ask"))) {
      QVERIFY2(line * kLine < content_y + kScreen,
               qPrintable(QString::number(line)));
    }
    QTRY_VERIFY(linesOf(QStringLiteral("drop")).contains(0));
  }
};

QTEST_MAIN(TestUiOnScreenImage)
#include "tst_ui_onscreenimage.moc"
