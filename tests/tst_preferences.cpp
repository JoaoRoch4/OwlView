// SPDX-License-Identifier: BSD-3-Clause

#include <QSettings>
#include <QSignalSpy>
#include <QString>
#include <QTest>

#include "applocale.h"
#include "preferences.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
class TestPreferences : public QObject {
  Q_OBJECT

 private slots:
  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  void defaultsMatchTheHandoff() {
    const Preferences prefs(nullptr);
    QVERIFY(prefs.resume());
    QVERIFY(prefs.keepScreenOn());
    QVERIFY(prefs.offerReduce());
    QCOMPARE(prefs.holdSeconds(), 0.6);
    QCOMPARE(prefs.reduceDestination(), Preferences::AskEachTime);
    // The phone's language (the user's request of 2026-11-28).
    QCOMPARE(prefs.language(), QStringLiteral("system"));
    // A hold plays the video, as the Image Board Helper's (2026-11-16),
    // muted.
    QCOMPARE(prefs.holdPreview(), Preferences::Play);
    // Full screen (2026-11-25): a video's near-shape rule as before, and the
    // whole app on the whole screen (bars hidden, the cutout used: the
    // user's request).
    QCOMPARE(prefs.fullScreenFill(), Preferences::NearShape);
    QVERIFY(prefs.immersive());
    QVERIFY(!prefs.previewSound());
    QCOMPARE(prefs.controlsStyle(), Preferences::Bar);
    // Thumbnails as compressed WebP (2026-11-18, after a benchmark on the
    // phone: about 15 KB a thumbnail against BMP's 880).
    QVERIFY(prefs.compressThumbs());
    // The Vulkanic Ashes glass and its blur, on (2026-11-20).
    QVERIFY(prefs.glass());
    QVERIFY(prefs.glassBlur());
    // How much shows through every glass panel (2026-11-23): the menu's
    // alpha of 0.8, the glass the user approved.
    QCOMPARE(prefs.glassTransparency(), 0.2);
  }

  // The glass's transparency: from none to 0.8 (the panels stay readable),
  // in steps of 0.05 (a slider's, not 0.30000001).
  void glassTransparencyIsClampedAndStepped() {
    Preferences prefs(nullptr);
    prefs.setGlassTransparency(1.5);
    QCOMPARE(prefs.glassTransparency(), 0.8);
    prefs.setGlassTransparency(-1);
    QCOMPARE(prefs.glassTransparency(), 0.0);
    prefs.setGlassTransparency(0.333);
    QCOMPARE(prefs.glassTransparency(), 0.35);
  }

  // The user's choice: Play only while the main video doesn't play.
  void previewPlaysOnlyWithPlayAndTheMainPaused() {
    Preferences prefs(nullptr);
    QVERIFY(prefs.previewPlays(false));
    QVERIFY(!prefs.previewPlays(true));
    prefs.setHoldPreview(Preferences::Slides);
    QVERIFY(!prefs.previewPlays(false));
  }

  // The Qt window's full screen state: the player's own here (the host), and
  // on Android also the whole app's while immersive (Preferences.cpp).
  void windowFullScreenFollowsThePlayerOnTheHost() {
    Preferences prefs(nullptr);
    prefs.setImmersive(true);
    QVERIFY(prefs.windowFullScreen(true));
#ifdef Q_OS_ANDROID
    QVERIFY(prefs.windowFullScreen(false));
#else
    QVERIFY(!prefs.windowFullScreen(false));
#endif
    prefs.setImmersive(false);
    QVERIFY(prefs.windowFullScreen(true));
    QVERIFY(!prefs.windowFullScreen(false));
  }

  // The room the screens keep by the camera and the system bars (the share
  // of the QML's SafeArea margins): none while immersive, the whole app
  // under the camera too (the user, 2026-11-28: "esconde os símbolos mas
  // continua cortado"), and it says so when it changes.
  void immersiveKeepsNoRoomForTheCamera() {
    Preferences prefs(nullptr);
    prefs.setImmersive(true);
    QCOMPARE(prefs.screenRoom(), 0.0);
    QSignalSpy changed(&prefs, &Preferences::immersiveChanged);
    prefs.setImmersive(false);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(prefs.screenRoom(), 1.0);
  }

  void holdSecondsRejectsOtherValues() {
    Preferences prefs(nullptr);
    QSignalSpy changed(&prefs, &Preferences::holdSecondsChanged);
    prefs.setHoldSeconds(0.5);
    QCOMPARE(prefs.holdSeconds(), 0.6);
    QCOMPARE(changed.count(), 0);
    // 0.4 from arithmetic is still the 0.4 choice.
    prefs.setHoldSeconds(0.1 + 0.3);
    QCOMPARE(prefs.holdSeconds(), 0.4);
    QCOMPARE(changed.count(), 1);
    prefs.setHoldSeconds(0.4);
    QCOMPARE(changed.count(), 1);
  }

  void valuesSurviveARestart() {
    {
      Preferences prefs(nullptr);
      prefs.setResume(false);
      prefs.setKeepScreenOn(false);
      prefs.setHoldSeconds(1.0);
      prefs.setOfferReduce(false);
      prefs.setReduceDestination(Preferences::OwnFolder);
      prefs.setLanguage(QStringLiteral("pt_BR"));
      prefs.setHoldPreview(Preferences::Slides);
      prefs.setPreviewSound(true);
      prefs.setControlsStyle(Preferences::Floating);
      prefs.setCompressThumbs(false);
      prefs.setGlass(false);
      prefs.setGlassBlur(false);
      prefs.setGlassTransparency(0.55);
      prefs.setFullScreenFill(Preferences::WholeVideo);
      prefs.setImmersive(false);
    }
    const Preferences prefs(nullptr);
    QCOMPARE(prefs.fullScreenFill(), Preferences::WholeVideo);
    QVERIFY(!prefs.immersive());
    QVERIFY(!prefs.resume());
    QVERIFY(!prefs.keepScreenOn());
    QCOMPARE(prefs.holdSeconds(), 1.0);
    QVERIFY(!prefs.offerReduce());
    QCOMPARE(prefs.reduceDestination(), Preferences::OwnFolder);
    QCOMPARE(prefs.language(), QStringLiteral("pt_BR"));
    QCOMPARE(prefs.holdPreview(), Preferences::Slides);
    QVERIFY(prefs.previewSound());
    QCOMPARE(prefs.controlsStyle(), Preferences::Floating);
    QVERIFY(!prefs.compressThumbs());
    QVERIFY(!prefs.glass());
    QVERIFY(!prefs.glassBlur());
    QCOMPARE(prefs.glassTransparency(), 0.55);
    // Kept as plain values, not serialized QVariants.
    QSettings settings;
    QCOMPARE(settings.value(QStringLiteral("prefs/reduceDestination")).toInt(),
             3);
  }

  void unknownSavedValuesReadAsTheDefaults() {
    {
      QSettings settings;
      settings.setValue(QStringLiteral("prefs/holdSeconds"), 3.0);
      settings.setValue(QStringLiteral("prefs/reduceDestination"), 9);
      settings.setValue(QStringLiteral("prefs/controlsStyle"), 7);
      settings.setValue(QStringLiteral("prefs/fullScreenFill"), 9);
      settings.setValue(QStringLiteral("prefs/language"), QStringLiteral("xx"));
      settings.sync();
    }
    Preferences prefs(nullptr);
    QCOMPARE(prefs.holdSeconds(), 0.6);
    QCOMPARE(prefs.reduceDestination(), Preferences::AskEachTime);
    QCOMPARE(prefs.language(), QStringLiteral("system"));
    QCOMPARE(prefs.controlsStyle(), Preferences::Bar);
    QCOMPARE(prefs.fullScreenFill(), Preferences::NearShape);
    // And are refused when set.
    QSignalSpy changed(&prefs, &Preferences::languageChanged);
    prefs.setLanguage(QStringLiteral("fr"));
    prefs.setReduceDestination(static_cast<Preferences::ReduceDestination>(7));
    QCOMPARE(prefs.language(), QStringLiteral("system"));
    QCOMPARE(prefs.reduceDestination(), Preferences::AskEachTime);
    QCOMPARE(changed.count(), 0);
  }

  // Image Board Helper's server: off, with no token, until switched on.
  void scriptBridgeStartsOffWithoutAToken() {
    const Preferences prefs(nullptr);
    QVERIFY(!prefs.scriptBridge());
    QVERIFY(prefs.bridgeToken().isEmpty());
  }

  // 8 characters, none that another could be taken for (0 O, 1 l I): what
  // the user types into the script (the user's request of 2026-11-18).
  void switchingTheBridgeOnMakesAToken() {
    Preferences prefs(nullptr);
    QSignalSpy token_changed(&prefs, &Preferences::bridgeTokenChanged);
    prefs.setScriptBridge(true);
    QVERIFY(prefs.scriptBridge());
    const QString token = prefs.bridgeToken();
    QCOMPARE(token.size(), 8);
    for (const QChar c : token) {
      QVERIFY2(c.isLetterOrNumber() && c.unicode() < 0x80, qPrintable(token));
      QVERIFY2(!QStringLiteral("0O1lI").contains(c), qPrintable(token));
    }
    QCOMPARE(token_changed.count(), 1);
    // Off and on again: the same token.
    prefs.setScriptBridge(false);
    prefs.setScriptBridge(true);
    QCOMPARE(prefs.bridgeToken(), token);
    QCOMPARE(token_changed.count(), 1);
  }

  void aNewTokenReplacesTheOld() {
    Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    const QString first = prefs.bridgeToken();
    QSignalSpy token_changed(&prefs, &Preferences::bridgeTokenChanged);
    prefs.newBridgeToken();
    QCOMPARE(token_changed.count(), 1);
    QVERIFY(prefs.bridgeToken() != first);
    QCOMPARE(prefs.bridgeToken().size(), 8);
  }

  void theBridgeAndItsTokenSurviveARestart() {
    QString token;
    {
      Preferences prefs(nullptr);
      prefs.setScriptBridge(true);
      token = prefs.bridgeToken();
    }
    const Preferences prefs(nullptr);
    QVERIFY(prefs.scriptBridge());
    QCOMPARE(prefs.bridgeToken(), token);
  }

  void instanceIsTheOneAlive() {
    QVERIFY(Preferences::instance() == nullptr);
    {
      const Preferences prefs(nullptr);
      QCOMPARE(Preferences::instance(), &prefs);
    }
    QVERIFY(Preferences::instance() == nullptr);
  }

  // "system" (the phone's language) is a choice like the others: picked
  // after another, it is kept and survives a restart.
  void theSystemsLanguageIsAChoice() {
    {
      Preferences prefs(nullptr);
      prefs.setLanguage(QStringLiteral("pt_BR"));
      QSignalSpy changed(&prefs, &Preferences::languageChanged);
      prefs.setLanguage(QStringLiteral("system"));
      QCOMPARE(prefs.language(), QStringLiteral("system"));
      QCOMPARE(changed.count(), 1);
    }
    const Preferences prefs(nullptr);
    QCOMPARE(prefs.language(), QStringLiteral("system"));
  }

  // The language the texts are in: a language picked is that one; "system"
  // is the phone's, English when the app has no language for it.
  void aChoiceResolvesToALanguage() {
    QCOMPARE(
        applocale::resolve(QStringLiteral("system"), QStringLiteral("pt-BR")),
        QStringLiteral("pt_BR"));
    QCOMPARE(
        applocale::resolve(QStringLiteral("system"), QStringLiteral("pt-PT")),
        QStringLiteral("pt_BR"));
    QCOMPARE(
        applocale::resolve(QStringLiteral("system"), QStringLiteral("en-US")),
        QStringLiteral("en"));
    QCOMPARE(applocale::resolve(QStringLiteral("system"), QStringLiteral("fr")),
             QStringLiteral("en"));
    QCOMPARE(applocale::resolve(QStringLiteral("system"), QString()),
             QStringLiteral("en"));
    QCOMPARE(
        applocale::resolve(QStringLiteral("pt_BR"), QStringLiteral("en-US")),
        QStringLiteral("pt_BR"));
    QCOMPARE(applocale::resolve(QStringLiteral("en"), QStringLiteral("pt-BR")),
             QStringLiteral("en"));
  }

  // Android's "App languages" tag as the app's language: any Portuguese is
  // the app's Brazilian one, any English its English, others none.
  void anAppLocaleTagIsALanguage() {
    QCOMPARE(applocale::languageOf(QStringLiteral("pt-BR")),
             QStringLiteral("pt_BR"));
    QCOMPARE(applocale::languageOf(QStringLiteral("pt-PT")),
             QStringLiteral("pt_BR"));
    QCOMPARE(applocale::languageOf(QStringLiteral("en-US")),
             QStringLiteral("en"));
    QVERIFY(applocale::languageOf(QStringLiteral("fr")).isEmpty());
    QVERIFY(applocale::languageOf(QString()).isEmpty());
  }
};

QTEST_MAIN(TestPreferences)
#include "tst_preferences.moc"
