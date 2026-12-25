// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QObject>
#include <QQuickItem>
#include <QSize>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>

#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The player's controls over its stage, as UiMain lays them: what they are
// told decides whether they show, and nothing here writes their visible.
const QByteArray kScene =
    "import QtQuick\n"
    "import QtMultimedia\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    id: root\n"
    "    property bool picture\n"
    "    property bool home\n"
    "    property bool smallWindow\n"
    "    function show() { controls.show() }\n"
    "    MediaPlayer { id: mediaPlayer }\n"
    "    PlayerSession { id: session; player: mediaPlayer }\n"
    "    SeekPreview { id: seekPreview }\n"
    "    VideoStage {\n"
    "        id: stage\n"
    "        anchors.fill: parent\n"
    "        player: session\n"
    "        showingImage: root.picture\n"
    "    }\n"
    "    PlayerControls {\n"
    "        id: controls\n"
    "        objectName: \"controls\"\n"
    "        anchors.fill: parent\n"
    "        player: mediaPlayer\n"
    "        playerSession: session\n"
    "        preview: seekPreview\n"
    "        videoFrame: stage\n"
    "        overVideo: true\n"
    "        compact: true\n"
    "        showingImage: root.picture\n"
    "        covered: root.home\n"
    "        alone: root.smallWindow\n"
    "    }\n"
    "}\n";

}  // namespace

// The player's controls are the video's alone (the user, 2026-12-16: "Tira os
// controles do player aparecendo nas imagens"; 2026-12-25: "Conserta o bug do
// play aparecendo nas fotos que voltou").
class TestUiPlayerControls : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // A tap on a picture runs their show() all the same, for the top corner,
  // which follows the seek bar's fade: they stay out of sight.
  void theyHideOver_data() {
    QTest::addColumn<QString>("reason");
    QTest::newRow("a picture") << QStringLiteral("picture");
    QTest::newRow("Home") << QStringLiteral("home");
    QTest::newRow("the small window") << QStringLiteral("smallWindow");
  }
  void theyHideOver() {
    QFETCH(const QString, reason);
    const owl::core::Preferences prefs(nullptr);  // The app's singleton.
    UiHarness ui(QSize(360, 802));
    QQuickItem* root = ui.loadInline(kScene, {});
    QVERIFY(root);
    QVERIFY(QTest::qWaitForWindowExposed(&ui.view()));
    const QByteArray name = reason.toLatin1();
    QQuickItem* controls = ui.find(QStringLiteral("controls"));
    QQuickItem* button = ui.find(QStringLiteral("ratePortrait"));
    QVERIFY(controls && button);
    QVERIFY(controls->isVisible() && button->isVisible());

    root->setProperty(name.constData(), true);
    QVERIFY(QMetaObject::invokeMethod(root, "show"));
    QVERIFY(!controls->isVisible());
    QVERIFY(!button->isVisible());

    // A video again: back.
    root->setProperty(name.constData(), false);
    QVERIFY(controls->isVisible());
    QVERIFY(button->isVisible());
  }
};

QTEST_MAIN(TestUiPlayerControls)
#include "tst_ui_playercontrols.moc"
