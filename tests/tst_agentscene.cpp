// SPDX-License-Identifier: BSD-3-Clause

#include <QJsonArray>
#include <QJsonObject>
#include <QPointF>
#include <QQuickItem>
#include <QString>
#include <QTest>

#include "agentwindow.h"
#include "owl/external/qt/agent/scene.h"

using owl::external::qt::agent::hitAt;
using owl::external::qt::agent::Lookup;
using owl::external::qt::agent::lookup;
using owl::external::qt::agent::Selector;
using owl::external::qt::agent::selectorFrom;
using owl::external::qt::agent::treeOf;

namespace {

// Three rectangles 100x50 in a column (a, b, c), b under a MouseArea, two
// texts alike, and a hidden one.
const QByteArray kScene =
    "import QtQuick\n"
    "Item {\n"
    "  Column {\n"
    "    Rectangle { objectName: 'ra'; width: 100; height: 50;"
    " property string agentKey: 'a' }\n"
    "    Rectangle { objectName: 'rb'; width: 100; height: 50;"
    " property string agentKey: 'b'\n"
    "      MouseArea { objectName: 'area'; anchors.fill: parent } }\n"
    "    Rectangle { objectName: 'c'; width: 100; height: 50 }\n"
    "    Text { text: 'same' }\n"
    "    Text { text: 'same' }\n"
    "    Rectangle { objectName: 'gone'; visible: false; width: 10;"
    " height: 10; property string agentKey: 'gone' }\n"
    "  }\n"
    "}\n";

Selector keyed(const QString& key) {
  Selector selector;
  selector.key = key;
  return selector;
}

}  // namespace

// owl::qt-agent's scene (owl-stl, src/external/qt/agent/scene.cpp): what an
// agent names and what it means at the moment (owl-stl's
// docs/superpowers/plans/2026-12-27-owl-agent.md, Task 4).
class TestAgentScene : public QObject {
  Q_OBJECT

 private slots:
  void byKey() {
    AgentWindow window(kScene);
    QVERIFY(window.loaded() && window.exposed());
    const Lookup found = lookup(window.view(), keyed(QStringLiteral("b")));
    QCOMPARE(found.kind, Lookup::kFound);
    QCOMPARE(found.item.data(), window.item(QStringLiteral("rb")));
    QCOMPARE(found.point, QPointF(50, 75));
  }

  void byObjectName() {
    AgentWindow window(kScene);
    Selector selector;
    selector.objectName = QStringLiteral("c");
    const Lookup found = lookup(window.view(), selector);
    QCOMPARE(found.kind, Lookup::kFound);
    QCOMPARE(found.point, QPointF(50, 125));
  }

  // A hidden item doesn't count, by key or by name.
  void missing() {
    AgentWindow window(kScene);
    QCOMPARE(lookup(window.view(), keyed(QStringLiteral("z"))).kind,
             Lookup::kMissing);
    QCOMPARE(lookup(window.view(), keyed(QStringLiteral("gone"))).kind,
             Lookup::kMissing);
    Selector gone;
    gone.objectName = QStringLiteral("gone");
    QCOMPARE(lookup(window.view(), gone).kind, Lookup::kMissing);
  }

  void ambiguous() {
    AgentWindow window(kScene);
    Selector texts;
    texts.type = QStringLiteral("QQuickText");
    const Lookup both = lookup(window.view(), texts);
    QCOMPARE(both.kind, Lookup::kAmbiguous);
    QCOMPARE(both.matches.size(), qsizetype{2});

    texts.index = 1;
    const Lookup second = lookup(window.view(), texts);
    QCOMPARE(second.kind, Lookup::kFound);
    QCOMPARE(second.item.data(), both.matches.at(1));
  }

  void atAFraction() {
    AgentWindow window(kScene);
    Selector corner = keyed(QStringLiteral("a"));
    corner.at = QPointF(0.25, 0.5);
    QCOMPARE(lookup(window.view(), corner).point, QPointF(25, 25));
  }

  void aPoint() {
    AgentWindow window(kScene);
    QString why;
    const std::optional<Selector> point =
        selectorFrom(QJsonObject{{"x", 50}, {"y", 75}}, &why);
    QVERIFY(point.has_value());
    const Lookup found = lookup(window.view(), *point);
    QCOMPARE(found.kind, Lookup::kFound);
    QCOMPARE(found.point, QPointF(50, 75));
    QCOMPARE(found.item.data(), window.item(QStringLiteral("area")));
  }

  void selectorFields() {
    QString why;
    const std::optional<Selector> full = selectorFrom(
        QJsonObject{{"key", "k"}, {"index", 2}, {"at", QJsonArray{0, 1}}},
        &why);
    QVERIFY(full.has_value());
    QCOMPARE(full->key, QStringLiteral("k"));
    QCOMPARE(full->index, 2);
    QCOMPARE(full->at, QPointF(0, 1));
  }

  void selectorErrors_data() {
    QTest::addColumn<QJsonObject>("fields");
    QTest::newRow("nothing") << QJsonObject{};
    QTest::newRow("at out of range")
        << QJsonObject{{"key", "a"}, {"at", QJsonArray{2, 0}}};
    QTest::newRow("x without y") << QJsonObject{{"x", 10}};
    QTest::newRow("key not a string") << QJsonObject{{"key", 3}};
  }

  void selectorErrors() {
    QFETCH(QJsonObject, fields);
    QString why;
    QVERIFY(!selectorFrom(fields, &why).has_value());
    QVERIFY(!why.isEmpty());
  }

  void treeHasKeys() {
    AgentWindow window(kScene);
    const QJsonObject tree = treeOf(window.view());
    QCOMPARE(tree.value("truncated").toBool(true), false);
    QStringList keys;
    for (const QJsonValue& entry : tree.value("items").toArray()) {
      const QString key = entry.toObject().value("key").toString();
      if (!key.isEmpty()) keys.append(key);
    }
    QCOMPARE(keys, QStringList({QStringLiteral("a"), QStringLiteral("b")}));
  }

  void hitAtTheTop() {
    AgentWindow window(kScene);
    QCOMPARE(hitAt(window.view(), QPointF(50, 75)),
             window.item(QStringLiteral("area")));
    // No handler under a: the deepest item there.
    QCOMPARE(hitAt(window.view(), QPointF(50, 25)),
             window.item(QStringLiteral("ra")));
    QVERIFY(hitAt(window.view(), QPointF(500, 25)) == nullptr);
  }

  void hiddenWindow() {
    AgentWindow window(kScene);
    window.view()->hide();
    QTRY_VERIFY(!window.view()->isExposed());
    QCOMPARE(lookup(window.view(), keyed(QStringLiteral("a"))).kind,
             Lookup::kHidden);
    QCOMPARE(treeOf(window.view()), QJsonObject({{"hidden", true}}));
  }
};

QTEST_MAIN(TestAgentScene)
#include "tst_agentscene.moc"
