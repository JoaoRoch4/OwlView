// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QCoreApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QMetaObject>
#include <QObject>
#include <QQuickItem>
#include <QString>
#include <QTest>
#include <QVariant>

#include "preferences.h"
#include "uiharness.h"

namespace {

// The app's root as UiMain makes it: a BackScope counting its steps back,
// with a field (a search) and a dialog inside, as the drawers and the
// settings have.
const QByteArray kScene =
    "import QtQuick\n"
    "import QtQuick.Controls\n"
    "import MediaPlayer\n"
    "BackScope {\n"
    "    id: root\n"
    "    width: 360\n"
    "    height: 802\n"
    "    property int backs: 0\n"
    "    property AppDialog dialog: dialog\n"
    "    canGoBack: true\n"
    "    onGoBack: root.backs++\n"
    "    TextField {\n"
    "        objectName: \"field\"\n"
    "        width: 200\n"
    "    }\n"
    "    AppDialog {\n"
    "        id: dialog\n"
    "        Label { text: \"A dialog\" }\n"
    "    }\n"
    "}\n";

}  // namespace

// Android's Back (the user's report of 2026-11-23, "voltar sempre sai do
// app"): since Qt 6.12 a Back no item accepts sends the app to the background,
// so the app's root keeps the focus and takes it while there is something to
// go back to. Back is sent here as the Android plugin sends it: a press and a
// release to the window, Qt leaving the app alone when either was accepted.
class TestUiBackScope : public QObject {
  Q_OBJECT

  struct Scene {
    // The app's singleton: the Config the controls read asks for it.
    owl::core::Preferences prefs{nullptr};
    UiHarness ui;
    QQuickItem* root = nullptr;

    bool open() {
      root = ui.loadInline(kScene, {});
      return root != nullptr && QTest::qWaitForWindowActive(&ui.view());
    }
    int backs() const { return root->property("backs").toInt(); }
    QObject* dialog() const {
      return root->property("dialog").value<QObject*>();
    }
    // Back pressed and released; whether the app keeps it.
    bool back() {
      QKeyEvent press(QEvent::KeyPress, Qt::Key_Back, Qt::NoModifier);
      QCoreApplication::sendEvent(&ui.view(), &press);
      QKeyEvent release(QEvent::KeyRelease, Qt::Key_Back, Qt::NoModifier);
      QCoreApplication::sendEvent(&ui.view(), &release);
      return press.isAccepted() || release.isAccepted();
    }
  };

 private slots:
  // Something to go back to: Back is taken, one step at a time.
  void itTakesBackWhileItCanGoBack() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.root->hasActiveFocus());
    QVERIFY(scene.back());
    QCOMPARE(scene.backs(), 1);
    QVERIFY(scene.back());
    QCOMPARE(scene.backs(), 2);
  }

  // Nothing left (Home itself): Back goes on to Qt, which sends the app
  // to the background.
  void itLeavesBackToQtWhenNothingIsLeft() {
    Scene scene;
    QVERIFY(scene.open());
    scene.root->setProperty("canGoBack", false);
    QTRY_VERIFY(scene.root->hasActiveFocus());
    QVERIFY(!scene.back());
    QCOMPARE(scene.backs(), 0);
  }

  // From a field inside (a drawer's search), Back still comes up to it.
  void backFromAFieldInsideReachesIt() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* field = scene.ui.find(QStringLiteral("field"));
    QVERIFY(field);
    field->forceActiveFocus();
    QTRY_VERIFY(field->hasActiveFocus());
    QVERIFY(scene.back());
    QCOMPARE(scene.backs(), 1);
  }

  // The focus gone out of it (to the window's own content item, where no
  // key would find it): it takes it back.
  void theFocusComesBack() {
    Scene scene;
    QVERIFY(scene.open());
    scene.ui.view().contentItem()->forceActiveFocus();
    QTRY_VERIFY(scene.root->hasActiveFocus());
    QVERIFY(scene.back());
    QCOMPARE(scene.backs(), 1);
  }

  // A dialog open has the focus: Back never acts under it (on Android Qt
  // closes it), and once it closes the focus comes back.
  void aDialogHasTheFocusMeanwhile() {
    Scene scene;
    QVERIFY(scene.open());
    QObject* dialog = scene.dialog();
    QVERIFY(dialog);
    QVERIFY(QMetaObject::invokeMethod(dialog, "open"));
    QTRY_VERIFY(dialog->property("opened").toBool());
    QTRY_VERIFY(!scene.root->hasActiveFocus());
    scene.back();
    QCOMPARE(scene.backs(), 0);
    QVERIFY(QMetaObject::invokeMethod(dialog, "close"));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(scene.root->hasActiveFocus());
    QVERIFY(scene.back());
    QCOMPARE(scene.backs(), 1);
  }
};

QTEST_MAIN(TestUiBackScope)
#include "tst_ui_backscope.moc"
