// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QCoreApplication>
#include <QList>
#include <QQuickItem>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QTranslator>

#include "appaccess.h"
#include "applocale.h"
#include "apptranslator.h"
#include "preferences.h"
#include "tagscan.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The settings' Language section as the panel holds it: a tap on the header
// opens the options, a pick closes them.
const QByteArray kSection =
    "import QtQuick\n"
    "import Ui\n"
    "LanguageSettings {\n"
    "    id: section\n"
    "    height: implicitHeight\n"
    "    onToggled: section.open = !section.open\n"
    "    onChosen: section.open = false\n"
    "}\n";

// The visible option named name (the choice's radio rows) inside item.
QQuickItem* optionIn(QQuickItem* item, const QString& name) {
  const QList<QQuickItem*> children = item->childItems();
  for (QQuickItem* child : children) {
    if (child->isVisible() && child->property("modelData").toString() == name) {
      return child;
    }
    if (QQuickItem* found = optionIn(child, name)) return found;
  }
  return nullptr;
}

// The section loaded, its texts switched by the app's translator.
struct Scene {
  owl::core::Preferences prefs{
      nullptr};  // The app's singleton, which the section reads.
  // The settings' Image Board Helper page reads it (the tags of the
  // files kept).
  owl::jobs::TagScan scan{nullptr};
  UiHarness ui;
  owl::presentation::ui::AppTranslator translator{prefs, *ui.view().engine()};

  bool open() { return ui.loadInline(kSection, {}) != nullptr; }

  QQuickItem* choice() const {
    return ui.find(QStringLiteral("languageChoice"));
  }
  QString label() const {
    QQuickItem* item = choice();
    return item ? item->property("label").toString() : QString();
  }
  // The header tapped, then the option named name.
  bool pick(const QString& name) {
    QQuickItem* item = choice();
    if (!item) return false;
    ui.tap(item);
    QQuickItem* option = nullptr;
    if (!QTest::qWaitFor(
            [&] { return (option = optionIn(item, name)) != nullptr; })) {
      return false;
    }
    ui.tap(option);
    return true;
  }
};

}  // namespace

// The app's texts in Portuguese (i18n/qtmediaplayer_pt_BR.ts, built in as
// AppTranslator's catalog), switched live from the settings.
class TestUiTranslation : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // The catalog is built in and translates, plurals included.
  void theCatalogTranslates() {
    QVERIFY(
        owl::presentation::ui::AppTranslator::catalogOf(QStringLiteral("en"))
            .isEmpty());
    QTranslator translator;
    QVERIFY(translator.load(owl::presentation::ui::AppTranslator::catalogOf(
        QStringLiteral("pt_BR"))));
    QCOMPARE(translator.language(), QStringLiteral("pt_BR"));
    QCOMPARE(translator.translate("SettingsPanel", "Settings"),
             QStringLiteral("Configurações"));
    QCOMPARE(translator.translate("InfoPage", "%n chapter(s)", nullptr, 1),
             QStringLiteral("%n capítulo"));
    QCOMPARE(translator.translate("InfoPage", "%n chapter(s)", nullptr, 3),
             QStringLiteral("%n capítulos"));
  }

  // The language saved before is the one at start, before any QML.
  void theSavedLanguageComesAtStart() {
    {
      owl::core::Preferences prefs(nullptr);
      prefs.setLanguage(QStringLiteral("pt_BR"));
    }
    Scene scene;
    QCOMPARE(scene.translator.language(), QStringLiteral("pt_BR"));
    QCOMPARE(QCoreApplication::translate("SettingsPanel", "Settings"),
             QStringLiteral("Configurações"));
    QVERIFY(scene.open());
    QCOMPARE(scene.label(), QStringLiteral("Idioma"));
  }

  // Picking Português switches the texts on the screen at once; English
  // switches them back.
  void pickingALanguageSwitchesTheTexts() {
    Scene scene;
    // English, whatever the runner's own language is.
    scene.prefs.setLanguage(QStringLiteral("en"));
    QVERIFY(scene.open());
    QCOMPARE(scene.label(), QStringLiteral("Language"));
    QVERIFY(scene.pick(QStringLiteral("Português (Brasil)")));
    QTRY_COMPARE(scene.prefs.language(), QStringLiteral("pt_BR"));
    QTRY_COMPARE(scene.label(), QStringLiteral("Idioma"));
    QCOMPARE(scene.translator.language(), QStringLiteral("pt_BR"));
    scene.ui.shot(QStringLiteral("portuguese"));
    QVERIFY(scene.pick(QStringLiteral("English")));
    QTRY_COMPARE(scene.prefs.language(), QStringLiteral("en"));
    QTRY_COMPARE(scene.label(), QStringLiteral("Language"));
    QCOMPARE(QCoreApplication::translate("SettingsPanel", "Settings"),
             QStringLiteral("Settings"));
  }

  // "System default", the first option (in Portuguese while the texts are),
  // goes back to the phone's language.
  void pickingTheSystemsFollowsThePhone() {
    Scene scene;
    scene.prefs.setLanguage(QStringLiteral("pt_BR"));
    QVERIFY(scene.open());
    QVERIFY(scene.pick(QStringLiteral("Padrão do sistema")));
    QTRY_COMPARE(scene.prefs.language(), QStringLiteral("system"));
    // Asked off the GUI thread: a moment later.
    QTRY_COMPARE(
        scene.translator.language(),
        owl::android::app::applocale::resolve(
            QStringLiteral("system"), owl::android::app::applocale::device()));
  }

  // The phone's language asked for "system" comes after the user picked
  // another: the pick stands.
  void aLateAnswerDoesNotUndoAPick() {
    Scene scene;
    scene.prefs.setLanguage(QStringLiteral("en"));
    scene.prefs.setLanguage(QStringLiteral("system"));
    scene.prefs.setLanguage(QStringLiteral("pt_BR"));
    QTest::qWait(100);
    QCOMPARE(scene.translator.language(), QStringLiteral("pt_BR"));
  }

  // A change made elsewhere (Android's "App languages", adopted when the app
  // comes back) switches them too.
  void aChangeFromElsewhereSwitchesTheTexts() {
    Scene scene;
    QVERIFY(scene.open());
    scene.prefs.setLanguage(QStringLiteral("pt_BR"));
    QTRY_COMPARE(scene.label(), QStringLiteral("Idioma"));
    scene.prefs.setLanguage(QStringLiteral("en"));
    QTRY_COMPARE(scene.label(), QStringLiteral("Language"));
  }

  // Texts made in C++ (the Permissions section's) switch too, not only the
  // QML's qsTr(): an AppAccess made in English follows a switch.
  void thePermissionsSwitchToo() {
    Scene scene;
    scene.prefs.setLanguage(QStringLiteral("en"));
    owl::android::app::AppAccess access;
    QSignalSpy changed(&access, &owl::android::app::AppAccess::itemsChanged);
    QCOMPARE(access.items().first().title,
             QStringLiteral("Videos, music and pictures"));
    scene.prefs.setLanguage(QStringLiteral("pt_BR"));
    QCOMPARE(access.items().first().title,
             QStringLiteral("Vídeos, músicas e fotos"));
    QCOMPARE(changed.count(), 1);
    scene.prefs.setLanguage(QStringLiteral("en"));
    QCOMPARE(access.items().first().title,
             QStringLiteral("Videos, music and pictures"));
  }
};

QTEST_MAIN(TestUiTranslation)
#include "tst_ui_translation.moc"
