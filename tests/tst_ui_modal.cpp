// SPDX-License-Identifier: BSD-3-Clause
// Every modal keeps its touches (the user, 2026-12-22: "quando você abre um
// modal, ele continua tocando atrás. Então, se você fizer um movimento,
// atrás se mexe", and of the tags window: "certeza que ele vai vazar"): the
// app's modals over a screen that counts what reaches it, as UiMain has them
// (declared inside what Modals.open switches off), dragged as a finger does.

#include <QByteArray>
#include <QCoreApplication>
#include <QQuickItem>
#include <QStandardPaths>
#include <QString>
#include <QTest>

#include "preferences.h"
#include "uiharness.h"

namespace {

// Behind: a list, a DragHandler over it all and a field, as Home, the
// player and the search bar are.
const QByteArray kScene =
    "import QtQuick\n"
    "import QtQuick.Controls.Material\n"
    "import Ui\n"
    "import MediaControls\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "  id: root\n"
    "  height: 802\n"
    "  property int moved: 0\n"
    "  property int tapped: 0\n"
    "  property bool modal: Modals.open\n"
    "  function show(what: string) {\n"
    "    if (what === 'tags') tags.openWith('')\n"
    "    else if (what === 'menu') menu.popup(20, 200)\n"
    "    else if (what === 'error') { error.errorMsg = 'x'; error.open() }\n"
    "    else dialog.open()\n"
    "  }\n"
    "  function hide() {\n"
    "    tags.close(); menu.close(); error.close(); dialog.close()\n"
    "  }\n"
    "  Item {\n"
    "    anchors.fill: parent\n"
    "    enabled: !Modals.open\n"
    "    ListView {\n"
    "      id: behind\n"
    "      objectName: 'behind'\n"
    "      anchors.fill: parent\n"
    "      model: 100\n"
    "      delegate: Text { height: 40; text: 'row' }\n"
    "      onContentYChanged: root.moved++\n"
    "    }\n"
    "    DragHandler {\n"
    "      target: null\n"
    "      grabPermissions: PointerHandler.CanTakeOverFromAnything\n"
    "      onTranslationChanged: root.moved++\n"
    "    }\n"
    "    PinchHandler { target: null; onScaleChanged: root.moved++ }\n"
    "    TapHandler { onTapped: root.tapped++ }\n"
    "    TextInput { objectName: 'field'; y: 760; width: 200; height: 30 }\n"
    "    TagWindow { id: tags }\n"
    "    ErrorPopup { id: error }\n"
    "    SmoothMenu {\n"
    "      id: menu\n"
    "      MenuItem { objectName: 'menuRow'; text: 'a' }\n"
    "      MenuItem { text: 'b' }\n"
    "    }\n"
    "    AppDialog {\n"
    "      id: dialog\n"
    "      ListView {\n"
    "        objectName: 'inner'\n"
    "        implicitHeight: 200\n"
    "        width: parent.width\n"
    "        model: 50\n"
    "        clip: true\n"
    "        delegate: Text { height: 40; text: 'row' }\n"
    "      }\n"
    "    }\n"
    "  }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};
  UiHarness ui;
  QQuickItem* root = nullptr;

  bool open() {
    root = ui.loadInline(kScene, {});
    return root != nullptr;
  }
  int moved() const { return root->property("moved").toInt(); }
  int tapped() const { return root->property("tapped").toInt(); }
  bool modal() const { return root->property("modal").toBool(); }
  bool show(const QString& what) {
    QMetaObject::invokeMethod(root, "show", Q_ARG(QString, what));
    // The enter transition too.
    if (!QTest::qWaitFor([this] { return modal(); })) return false;
    QTest::qWait(400);
    return true;
  }
  void hide() { QMetaObject::invokeMethod(root, "hide"); }
};

}  // namespace

class TestUiModal : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // The screen behind does move with no modal over it: the test can fail.
  void withNoModalTheScreenMoves() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(!scene.modal());
    scene.ui.drag(scene.ui.find(QStringLiteral("behind")), QPointF(0, -200));
    QVERIFY(scene.moved() > 0);
  }

  void nothingReachesTheScreenBehind_data() {
    QTest::addColumn<QString>("what");
    QTest::addColumn<QString>("inside");
    QTest::newRow("tags") << "tags" << "tagList";
    QTest::newRow("dialog") << "dialog" << "inner";
    QTest::newRow("menu") << "menu" << "menuRow";
    QTest::newRow("error") << "error" << "";
  }

  void nothingReachesTheScreenBehind() {
    QFETCH(const QString, what);
    QFETCH(const QString, inside);
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.show(what));
    const int before = scene.moved();
    if (!inside.isEmpty()) {
      QQuickItem* const list = scene.ui.find(inside);
      QVERIFY(list != nullptr);
      QVERIFY(list->isEnabled());  // The modal itself still works.
      scene.ui.drag(list, QPointF(0, -150));
      if (scene.modal()) scene.ui.drag(list, QPointF(0, 150));
      if (scene.modal()) scene.ui.drag(list, QPointF(120, 0));
      QCOMPARE(scene.moved(), before);
    }
    // Outside it: a tap closes it, no more.
    if (scene.modal()) {
      QTest::mouseClick(&scene.ui.view(), Qt::LeftButton, {}, QPoint(4, 4));
      QCOMPARE(scene.tapped(), 0);
      QTRY_VERIFY(!scene.modal());
    }
    QCOMPARE(scene.moved(), before);
    // And the screen is alive again.
    scene.ui.drag(scene.ui.find(QStringLiteral("behind")), QPointF(0, -200));
    QVERIFY(scene.moved() > before);
  }

  // A menu that closes lets the screen go at once, not when its fade ends:
  // the drag right after a choice is for what is behind.
  void aClosingMenuLetsGo() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.show(QStringLiteral("menu")));
    const int before = scene.moved();
    scene.ui.tap(scene.ui.find(QStringLiteral("menuRow")));
    QCoreApplication::processEvents();
    QVERIFY(!scene.modal());
    scene.ui.drag(scene.ui.find(QStringLiteral("behind")), QPointF(0, -200));
    QVERIFY(scene.moved() > before);
    // Gone, it opens as a modal again (while it fades, Qt ignores popup()).
    QTest::qWait(400);
    QVERIFY(scene.show(QStringLiteral("menu")));
    const int again = scene.moved();
    scene.ui.drag(scene.ui.find(QStringLiteral("menuRow")), QPointF(0, 150));
    QCOMPARE(scene.moved(), again);
  }

  // Android's Back is for the modal, whatever had the focus: Escape here, the
  // key Qt's popups take off Android, by the same path.
  void backClosesTheModal() {
    for (const char* what : {"menu", "dialog", "tags", "error"}) {
      Scene scene;
      QVERIFY(scene.open());
      scene.ui.find(QStringLiteral("field"))->forceActiveFocus();
      QVERIFY(scene.show(QString::fromLatin1(what)));
      QTest::keyClick(&scene.ui.view(), Qt::Key_Escape);
      QVERIFY2(QTest::qWaitFor([&] { return !scene.modal(); }), what);
    }
  }

  // The field that had the focus has it again after the modal.
  void theFocusComesBack() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* const field = scene.ui.find(QStringLiteral("field"));
    field->forceActiveFocus();
    QVERIFY(field->hasActiveFocus());
    QVERIFY(scene.show(QStringLiteral("dialog")));
    QVERIFY(!field->hasActiveFocus());
    scene.hide();
    QTRY_VERIFY(!scene.modal());
    QTRY_VERIFY(field->hasActiveFocus());
  }
};

QTEST_MAIN(TestUiModal)
#include "tst_ui_modal.moc"
