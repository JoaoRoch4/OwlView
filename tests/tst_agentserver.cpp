// SPDX-License-Identifier: BSD-3-Clause

#include <QDateTime>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointingDevice>
#include <QQuickItem>
#include <QSize>
#include <QString>
#include <QTcpSocket>
#include <QTest>
#include <QTimer>
#include <memory>

#include "agentwindow.h"
#include "owl/external/qt/agent/agent.h"
#include "owl/external/qt/agent/appside.h"
#include "owl/external/qt/log/ring.h"

using owl::external::qt::agent::Agent;
using owl::external::qt::agent::AppSide;
using owl::external::qt::agent::CommandHelp;
using owl::external::qt::log::Record;
using owl::external::qt::log::Ring;

namespace {

// A keyed button and a list below it.
const QByteArray kApp =
    "import QtQuick\n"
    "Item {\n"
    "  MouseArea { objectName: 'button'; x: 20; y: 20; width: 120;"
    " height: 60\n"
    "    property string agentKey: 'the-button'; property int clicks: 0\n"
    "    onClicked: clicks++ }\n"
    "  ListView { objectName: 'list'; y: 200; width: 360; height: 440;"
    " model: 200\n"
    "    delegate: Rectangle { width: 360; height: 64; border.width: 1 } }\n"
    "}\n";

/** The app's part, as an app would derive it. */
class TestApp : public AppSide {
 public:
  QJsonObject state() const override { return QJsonObject{{"who", "test"}}; }
  QList<CommandHelp> commands() const override {
    return {{QStringLiteral("echo"), QStringLiteral("says it's done")}};
  }
  QJsonObject command(const QString& name, const QJsonObject&) override {
    return QJsonObject{{"done", true}, {"text", name}};
  }
  QStringList reports() const override { return {QStringLiteral("fixed")}; }
  QString reportsMissing() const override { return missing; }
  QByteArray report(const QString&) override { return "hi"; }

  QString missing;
};

/** Where an agent listens, read out of where(). */
struct Where {
  QHostAddress host;
  quint16 port = 0;
  QByteArray token;
};

Where whereOf(const QString& where) {
  const qsizetype space = where.indexOf(u' ');
  const QString address = where.left(space);
  const qsizetype colon = address.lastIndexOf(u':');
  Where parsed;
  parsed.host = QHostAddress(address.left(colon));
  parsed.port = address.mid(colon + 1).toUShort();
  parsed.token = where.mid(space + 1).sliced(6).toLatin1();  // "token="
  return parsed;
}

/**
 * One request, read until the server closes. Waits by turning the event
 * loop, as the routes run on this (the GUI) thread.
 */
class Call {
 public:
  Call(const Where& where, const QByteArray& method, const QByteArray& path,
       const QJsonObject& body = {}, const QByteArray& token = "default") {
    QObject::connect(&socket_, &QTcpSocket::readyRead,
                     [this] { data_ += socket_.readAll(); });
    socket_.connectToHost(where.host, where.port);
    QByteArray request =
        method + " /debug/" + path + " HTTP/1.1\r\nHost: agent\r\n";
    const QByteArray bearer = token == "default" ? where.token : token;
    if (!bearer.isEmpty()) {
      request += "Authorization: Bearer " + bearer + "\r\n";
    }
    QByteArray content;
    if (method == "POST") {
      content = QJsonDocument(body).toJson(QJsonDocument::Compact);
      request += "Content-Type: application/json\r\nContent-Length: " +
                 QByteArray::number(content.size()) + "\r\n";
    }
    socket_.write(request + "\r\n" + content);
  }

  /** Until the server closes, or ms. */
  bool wait(int ms = 15000) {
    QElapsedTimer clock;
    clock.start();
    while (socket_.state() != QAbstractSocket::UnconnectedState &&
           clock.elapsed() < ms) {
      QTest::qWait(10);
    }
    data_ += socket_.readAll();
    return socket_.state() == QAbstractSocket::UnconnectedState;
  }

  void abort() { socket_.abort(); }

  [[nodiscard]] QByteArray head() const {
    return data_.left(data_.indexOf("\r\n\r\n") + 4);
  }
  [[nodiscard]] QByteArray body() const {
    const qsizetype end = data_.indexOf("\r\n\r\n");
    return end < 0 ? QByteArray() : data_.mid(end + 4);
  }
  [[nodiscard]] int status() const {
    return data_.mid(9, 3).toInt();  // "HTTP/1.1 200 …"
  }
  [[nodiscard]] QJsonObject json() const {
    return QJsonDocument::fromJson(body()).object();
  }
  [[nodiscard]] QString dump() const { return QString::fromUtf8(data_); }

 private:
  QTcpSocket socket_;
  QByteArray data_;
};

void addLine(Ring& ring, const QString& message) {
  Record record;
  record.message = message;
  record.category = QStringLiteral("test");
  record.time = QDateTime::currentDateTime();
  ring.add(record);
}

}  // namespace

// owl::qt-agent's Agent (owl-stl, src/external/qt/agent/agent.cpp): the
// server, its routes and threads, end to end through a socket
// (owl-stl's docs/superpowers/plans/2026-12-27-owl-agent.md, Task 9).
class TestAgentServer : public QObject {
  Q_OBJECT

 private slots:
  void init() {
    window_ = std::make_unique<AgentWindow>(kApp);
    QVERIFY(window_->loaded() && window_->exposed());
    app_ = std::make_unique<TestApp>();
    ring_ = std::make_unique<Ring>(100);
    agent_ = std::make_unique<Agent>(window_->view(), app_.get(), ring_.get());
    QVERIFY2(agent_->start({.loopback = true}), qPrintable(agent_->error()));
    where_ = whereOf(agent_->where());
  }

  void cleanup() {
    agent_.reset();
    ring_.reset();
    app_.reset();
    window_.reset();
  }

  void noTokenNoAnswer() {
    Call none(where_, "GET", "state", {}, "");
    QVERIFY(none.wait());
    QCOMPARE(none.status(), 401);
    Call wrong(where_, "GET", "state", {}, "0123456789abcdef");
    QVERIFY(wrong.wait());
    QCOMPARE(wrong.status(), 401);
  }

  void noCors() {
    Call refused(where_, "GET", "state", {}, "");
    Call state(where_, "GET", "state");
    Call missing(where_, "GET", "nothing");
    for (Call* call : {&refused, &state, &missing}) {
      QVERIFY(call->wait());
      QVERIFY2(!call->head().contains("Access-Control"),
               qPrintable(call->dump()));
    }
  }

  void whereIsFresh() {
    const QString first = agent_->where();
    agent_->stop();
    QVERIFY(agent_->where().isEmpty());
    QVERIFY(agent_->start({.loopback = true}));
    const QString second = agent_->where();
    QVERIFY(whereOf(first).token != whereOf(second).token);
    QCOMPARE(whereOf(second).host, QHostAddress(QHostAddress::LocalHost));
    QCOMPARE(whereOf(second).token.size(), qsizetype{64});

    agent_->stop();
    QVERIFY(agent_->start());
    const QHostAddress random = whereOf(agent_->where()).host;
    QVERIFY(random.isInSubnet(QHostAddress(QStringLiteral("127.0.0.0")), 8));
    QVERIFY(random != QHostAddress(QHostAddress::LocalHost));
  }

  void stateHasTheAppsPart() {
    Call state(where_, "GET", "state");
    QVERIFY(state.wait());
    QCOMPARE(state.status(), 200);
    const QJsonObject json = state.json();
    QCOMPARE(json.value("app").toObject().value("who").toString(),
             QStringLiteral("test"));
    QCOMPARE(json.value("screen").toObject().value("width").toInt(), 360);
    QCOMPARE(json.value("ok").toBool(), true);
  }

  // What failed on the phone: the Home moved between the look and the tap.
  void tapByKeyAfterAMove() {
    Call find(where_, "GET", "find?key=the-button");
    QVERIFY(find.wait());
    QCOMPARE(find.status(), 200);
    QQuickItem* button = window_->item(QStringLiteral("button"));
    button->setY(button->y() + 81);
    Call tap(where_, "POST", "tap",
             QJsonObject{{"target", QJsonObject{{"key", "the-button"}}}});
    QVERIFY(tap.wait());
    QCOMPARE(tap.status(), 200);
    QCOMPARE(tap.json().value("hit").toObject().value("key").toString(),
             QStringLiteral("the-button"));
    QCOMPARE(button->property("clicks").toInt(), 1);
  }

  void scrollWaitsUntilSettled() {
    Call scroll(where_, "POST", "scroll",
                QJsonObject{{"target", QJsonObject{{"objectName", "list"}}},
                            {"pages", 1}});
    QVERIFY(scroll.wait());
    QCOMPARE(scroll.status(), 200);
    QQuickItem* list = window_->item(QStringLiteral("list"));
    QVERIFY(!list->property("moving").toBool());
    const double after =
        scroll.json().value("after").toObject().value("contentY").toDouble();
    QVERIFY(after > 0);
    QCOMPARE(after, list->property("contentY").toDouble());
  }

  void theGuiKeepsDrawingWhileAWaitIsOpen() {
    QQuickItem* list = window_->item(QStringLiteral("list"));
    int frames = 0;
    connect(window_->view(), &QQuickWindow::frameSwapped, this,
            [&frames] { ++frames; });
    list->setProperty("contentY", 4000);
    QMetaObject::invokeMethod(list, "flick", Q_ARG(qreal, 0),
                              Q_ARG(qreal, -4000));
    Call wait(where_, "POST", "wait",
              QJsonObject{{"target", QJsonObject{{"objectName", "list"}}}});
    QVERIFY(wait.wait());
    QCOMPARE(wait.status(), 200);
    QVERIFY(frames > 0);
  }

  void aSecondActionIsBusy() {
    const QJsonObject drag{
        {"x1", 180}, {"y1", 600}, {"x2", 180}, {"y2", 300}, {"ms", 600}};
    Call first(where_, "POST", "drag", drag);
    QTest::qWait(100);
    Call second(where_, "POST", "drag", drag);
    QVERIFY(second.wait());
    QCOMPARE(second.status(), 409);
    QVERIFY(first.wait());
    QCOMPARE(first.status(), 200);
  }

  void aClientThatLeftFreesTheFinger() {
    Call hold(where_, "POST", "hold",
              QJsonObject{{"x", 300}, {"y", 120}, {"ms", 2000}});
    QTest::qWait(200);
    hold.abort();
    QTest::qWait(2500);
    Call tap(where_, "POST", "tap", QJsonObject{{"x", 300}, {"y", 120}});
    QVERIFY(tap.wait());
    QCOMPARE(tap.status(), 200);
  }

  void shotIsPng() {
    Call shot(where_, "GET", "shot");
    QVERIFY(shot.wait());
    QCOMPARE(shot.status(), 200);
    QVERIFY(shot.head().contains("Content-Type: image/png\r\n"));
    QVERIFY(!shot.head().contains("Content-Length"));
    QCOMPARE(QImage::fromData(shot.body(), "PNG").size(), QSize(360, 640));
  }

  void filmLimits() {
    Call one(where_, "GET", "film?frames=1");
    Call fast(where_, "GET", "film?every=100");
    QVERIFY(one.wait() && fast.wait());
    QCOMPARE(one.status(), 400);
    QCOMPARE(fast.status(), 400);
    Call film(where_, "GET", "film?frames=3&every=200");
    QVERIFY(film.wait());
    QCOMPARE(film.status(), 200);
    QVERIFY(!QImage::fromData(film.body(), "PNG").isNull());
  }

  void commandsAndReports() {
    Call echo(where_, "POST", "command", QJsonObject{{"name", "echo"}});
    Call rm(where_, "POST", "command", QJsonObject{{"name", "rm"}});
    Call fixed(where_, "GET", "system/fixed");
    Call other(where_, "GET", "system/other");
    QVERIFY(echo.wait() && rm.wait() && fixed.wait() && other.wait());
    QCOMPARE(echo.status(), 200);
    QCOMPARE(echo.json().value("done").toBool(), true);
    QCOMPARE(rm.status(), 404);
    QCOMPARE(fixed.status(), 200);
    QCOMPARE(fixed.body(), QByteArray("hi"));
    QCOMPARE(other.status(), 404);

    app_->missing = QStringLiteral("no shell");
    Call missing(where_, "GET", "system/fixed");
    QVERIFY(missing.wait());
    QCOMPARE(missing.status(), 503);
    QVERIFY(missing.body().contains("no shell"));
  }

  void methodsAndRoutes() {
    Call post(where_, "POST", "state");
    Call nothing(where_, "GET", "nothing");
    QVERIFY(post.wait() && nothing.wait());
    QCOMPARE(post.status(), 405);
    QVERIFY(post.head().contains("Allow: GET\r\n"));
    QCOMPARE(nothing.status(), 404);
  }

  void logSince() {
    addLine(*ring_, QStringLiteral("first line"));
    const qint64 first = ring_->last();
    addLine(*ring_, QStringLiteral("second line"));
    Call log(where_, "GET", "log?since=" + QByteArray::number(first));
    QVERIFY(log.wait());
    QCOMPARE(log.status(), 200);
    const QJsonArray lines = log.json().value("lines").toArray();
    QCOMPARE(lines.size(), qsizetype{1});
    QVERIFY(lines.at(0).toObject().value("text").toString().contains(
        QStringLiteral("second line")));
    QCOMPARE(log.json().value("last").toInteger(), ring_->last());
  }

  // A person's finger while the agent drags.
  void realTouchFlag() {
    QPointingDevice* other = QTest::createTouchDevice();
    Call drag(
        where_, "POST", "drag",
        QJsonObject{
            {"x1", 180}, {"y1", 600}, {"x2", 180}, {"y2", 300}, {"ms", 600}});
    QTest::qWait(200);
    QTest::touchEvent(window_->view(), other)
        .press(0, QPoint(300, 120), window_->view());
    QTest::touchEvent(window_->view(), other)
        .release(0, QPoint(300, 120), window_->view());
    QVERIFY(drag.wait());
    QCOMPARE(drag.status(), 200);
    QCOMPARE(drag.json().value("userTouched").toBool(), true);
  }

 private:
  std::unique_ptr<AgentWindow> window_;
  std::unique_ptr<TestApp> app_;
  std::unique_ptr<Ring> ring_;
  std::unique_ptr<Agent> agent_;
  Where where_;
};

QTEST_MAIN(TestAgentServer)
#include "tst_agentserver.moc"
