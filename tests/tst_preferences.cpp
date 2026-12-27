// SPDX-License-Identifier: BSD-3-Clause

#include <QSettings>
#include <QSignalSpy>
#include <QString>
#include <QTest>

#include "applocale.h"
#include "localaddress.h"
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
    const owl::core::Preferences prefs(nullptr);
    QVERIFY(prefs.resume());
    QVERIFY(prefs.swipePages());
    QVERIFY(!prefs.swipeSideways());  // Up and down.
    QVERIFY(!prefs.scrollBar());
    QVERIFY(prefs.keepScreenOn());
    QVERIFY(prefs.autoPictureInPicture());
    QVERIFY(prefs.offerReduce());
    QCOMPARE(prefs.holdSeconds(), 0.6);
    QCOMPARE(prefs.reduceDestination(), owl::core::Preferences::AskEachTime);
    // The phone's language (the user's request of 2026-11-28).
    QCOMPARE(prefs.language(), QStringLiteral("system"));
    // A hold plays the video, as the Image Board Helper's (2026-11-16),
    // muted.
    QCOMPARE(prefs.holdPreview(), owl::core::Preferences::Play);
    // Full screen (2026-11-25): a video's near-shape rule as before, and the
    // whole app on the whole screen (bars hidden, the cutout used: the
    // user's request).
    QCOMPARE(prefs.fullScreenFill(), owl::core::Preferences::NearShape);
    QVERIFY(prefs.immersive());
    QVERIFY(!prefs.previewSound());
    // The thumbnails as they are, until `blur on` (the user, 2026-12-26).
    QVERIFY(!prefs.blurThumbs());
    // Louder than the file, by some (the user, 2026-12-23: "acho o som no
    // app muito baixo").
    QCOMPARE(prefs.soundBoost(), 6.0);
    QCOMPARE(prefs.controlsStyle(), owl::core::Preferences::Bar);
    // Thumbnails as compressed WebP (2026-11-18, after a benchmark on the
    // phone: about 15 KB a thumbnail against BMP's 880).
    QVERIFY(prefs.compressThumbs());
    // The Vulkanic Ashes glass and its blur, on (2026-11-20).
    QVERIFY(prefs.glass());
    QVERIFY(prefs.glassBlur());
    // And the lamp's light on it (the user, 2026-12-20: "Cria um toggle
    // para desligar esse efeito de iluminação também"), on.
    QVERIFY(prefs.glassLight());
    // The navigation's sound, on (the user, 2026-12-23).
    QVERIFY(prefs.uiSounds());
    // How much shows through every glass panel (2026-11-23): the menu's
    // alpha of 0.8, the glass the user approved.
    QCOMPARE(prefs.glassTransparency(), 0.2);
    // The log is off until switched on (the user, 2026-12-16: "deixa o log
    // do app e do script desligado por padrao"), in every build.
    QCOMPARE(prefs.logLevel(), QStringLiteral("off"));
  }

  // The glass's transparency: from none to 0.8 (the panels stay readable),
  // in steps of 0.05 (a slider's, not 0.30000001).
  void glassTransparencyIsClampedAndStepped() {
    owl::core::Preferences prefs(nullptr);
    prefs.setGlassTransparency(1.5);
    QCOMPARE(prefs.glassTransparency(), 0.8);
    prefs.setGlassTransparency(-1);
    QCOMPARE(prefs.glassTransparency(), 0.0);
    prefs.setGlassTransparency(0.333);
    QCOMPARE(prefs.glassTransparency(), 0.35);
  }

  // The user's choice: Play only while the main video doesn't play.
  void previewPlaysOnlyWithPlayAndTheMainPaused() {
    owl::core::Preferences prefs(nullptr);
    QVERIFY(prefs.previewPlays(false));
    QVERIFY(!prefs.previewPlays(true));
    prefs.setHoldPreview(owl::core::Preferences::Slides);
    QVERIFY(!prefs.previewPlays(false));
  }

  // The Qt window's full screen state: the player's own here (the host), and
  // on Android also the whole app's while immersive (Preferences.cpp).
  void windowFullScreenFollowsThePlayerOnTheHost() {
    owl::core::Preferences prefs(nullptr);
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
    owl::core::Preferences prefs(nullptr);
    prefs.setImmersive(true);
    QCOMPARE(prefs.screenRoom(), 0.0);
    QSignalSpy changed(&prefs, &owl::core::Preferences::immersiveChanged);
    prefs.setImmersive(false);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(prefs.screenRoom(), 1.0);
  }

  void holdSecondsRejectsOtherValues() {
    owl::core::Preferences prefs(nullptr);
    QSignalSpy changed(&prefs, &owl::core::Preferences::holdSecondsChanged);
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

  // What `blur on` hides comes back only once the phone's lock opens (the
  // user, 2026-12-26: a finger or the PIN, to switch it off). On at once.
  void theBlurGoesOffBehindTheLock() {
    static int asked;
    asked = 0;
    {
      owl::core::Preferences prefs(nullptr, [] { ++asked; });
      QSignalSpy changed(&prefs, &owl::core::Preferences::blurThumbsChanged);
      prefs.setBlurThumbs(true);
      QVERIFY(prefs.blurThumbs());
      QCOMPARE(asked, 0);
      QCOMPARE(changed.count(), 1);
      // Asked, and until there is an answer it stays.
      prefs.setBlurThumbs(false);
      QCOMPARE(asked, 1);
      QVERIFY(prefs.blurThumbs());
    }
    // Also in a restart (the first one gone, what it writes is written).
    const owl::core::Preferences reopened(nullptr, [] { ++asked; });
    QVERIFY(reopened.blurThumbs());
    QCOMPARE(asked, 1);
  }

  // Given up, it stays, and says so: a switch that moved goes back.
  void aLockThatStaysShutKeepsTheBlur() {
    using owl::android::app::ScreenLock;
    owl::core::Preferences prefs(nullptr, [] { ScreenLock::answer(false); });
    prefs.setBlurThumbs(true);
    QSignalSpy changed(&prefs, &owl::core::Preferences::blurThumbsChanged);
    prefs.setBlurThumbs(false);
    QVERIFY(prefs.blurThumbs());
    QCOMPARE(changed.count(), 1);
  }

  void aLockThatOpensEndsTheBlur() {
    using owl::android::app::ScreenLock;
    owl::core::Preferences prefs(nullptr, [] { ScreenLock::answer(true); });
    prefs.setBlurThumbs(true);
    prefs.setBlurThumbs(false);
    QVERIFY(!prefs.blurThumbs());
    // An answer nobody asked for switches nothing on.
    ScreenLock::answer(true);
    QVERIFY(!prefs.blurThumbs());
  }

  void valuesSurviveARestart() {
    {
      owl::core::Preferences prefs(nullptr);
      prefs.setResume(false);
      prefs.setSwipePages(false);
      prefs.setScrollBar(true);
      prefs.setKeepScreenOn(false);
      prefs.setHoldSeconds(1.0);
      prefs.setOfferReduce(false);
      prefs.setReduceDestination(owl::core::Preferences::OwnFolder);
      prefs.setLanguage(QStringLiteral("pt_BR"));
      prefs.setHoldPreview(owl::core::Preferences::Slides);
      prefs.setPreviewSound(true);
      prefs.setBlurThumbs(true);
      prefs.setControlsStyle(owl::core::Preferences::Floating);
      prefs.setCompressThumbs(false);
      prefs.setGlass(false);
      prefs.setGlassBlur(false);
      prefs.setGlassLight(false);
      prefs.setUiSounds(false);
      prefs.setGlassTransparency(0.55);
      prefs.setFullScreenFill(owl::core::Preferences::WholeVideo);
      prefs.setImmersive(false);
      prefs.setSwipeSideways(true);
      prefs.setAutoPictureInPicture(false);
    }
    const owl::core::Preferences prefs(nullptr);
    QCOMPARE(prefs.fullScreenFill(), owl::core::Preferences::WholeVideo);
    QVERIFY(!prefs.immersive());
    QVERIFY(!prefs.resume());
    QVERIFY(!prefs.swipePages());
    QVERIFY(prefs.swipeSideways());
    QVERIFY(prefs.scrollBar());
    QVERIFY(!prefs.keepScreenOn());
    QVERIFY(!prefs.autoPictureInPicture());
    QCOMPARE(prefs.holdSeconds(), 1.0);
    QVERIFY(!prefs.offerReduce());
    QCOMPARE(prefs.reduceDestination(), owl::core::Preferences::OwnFolder);
    QCOMPARE(prefs.language(), QStringLiteral("pt_BR"));
    QCOMPARE(prefs.holdPreview(), owl::core::Preferences::Slides);
    QVERIFY(prefs.previewSound());
    QVERIFY(prefs.blurThumbs());
    QCOMPARE(prefs.controlsStyle(), owl::core::Preferences::Floating);
    QVERIFY(!prefs.compressThumbs());
    QVERIFY(!prefs.glass());
    QVERIFY(!prefs.glassBlur());
    QVERIFY(!prefs.glassLight());
    QVERIFY(!prefs.uiSounds());
    QCOMPARE(prefs.glassTransparency(), 0.55);
    // Kept as plain values, not serialized QVariants.
    QSettings settings;
    QCOMPARE(settings.value(QStringLiteral("prefs/reduceDestination")).toInt(),
             3);
  }

  // The slider's whole decibels, from none to the most.
  void theSoundBoostKeepsToItsSteps() {
    owl::core::Preferences prefs(nullptr);
    QSignalSpy changed(&prefs, &owl::core::Preferences::soundBoostChanged);
    prefs.setSoundBoost(3.4);
    QCOMPARE(prefs.soundBoost(), 3.0);
    prefs.setSoundBoost(100);
    QCOMPARE(prefs.soundBoost(), owl::core::Preferences::kMaxSoundBoost);
    prefs.setSoundBoost(-1);
    QCOMPARE(prefs.soundBoost(), 0.0);
    QCOMPARE(changed.count(), 3);
    prefs.flushSettings();
    QCOMPARE(owl::core::Preferences(nullptr).soundBoost(), 0.0);
  }

  // The settings are written on Preferences' own worker, not the GUI
  // thread (the user, 2026-12-14: "passa ... as configurações pro
  // Worker"); flushSettings() waits for them.
  void aChangeReachesTheFileOffTheCallersThread() {
    owl::core::Preferences prefs(nullptr);
    prefs.setResume(false);
    prefs.flushSettings();
    QVERIFY(prefs.settingsWriterRan());
    QSettings settings;
    QCOMPARE(settings.value(QStringLiteral("prefs/resume"), true).toBool(),
             false);
  }

  // The log can be off, and stays off at the next start (the user,
  // 2026-12-14: "Nao tem opção pra desligar o log que consome processador").
  void theLogCanBeOff() {
    {
      owl::core::Preferences prefs(nullptr);
      prefs.setLogLevel(QStringLiteral("off"));
      QCOMPARE(prefs.logLevel(), QStringLiteral("off"));
    }
    const owl::core::Preferences prefs(nullptr);
    QCOMPARE(prefs.logLevel(), QStringLiteral("off"));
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
    owl::core::Preferences prefs(nullptr);
    QCOMPARE(prefs.holdSeconds(), 0.6);
    QCOMPARE(prefs.reduceDestination(), owl::core::Preferences::AskEachTime);
    QCOMPARE(prefs.language(), QStringLiteral("system"));
    QCOMPARE(prefs.controlsStyle(), owl::core::Preferences::Bar);
    QCOMPARE(prefs.fullScreenFill(), owl::core::Preferences::NearShape);
    // And are refused when set.
    QSignalSpy changed(&prefs, &owl::core::Preferences::languageChanged);
    prefs.setLanguage(QStringLiteral("fr"));
    prefs.setReduceDestination(
        static_cast<owl::core::Preferences::ReduceDestination>(7));
    QCOMPARE(prefs.language(), QStringLiteral("system"));
    QCOMPARE(prefs.reduceDestination(), owl::core::Preferences::AskEachTime);
    QCOMPARE(changed.count(), 0);
  }

  // Image Board Helper's server: off, with no address, until switched on; the
  // debug bridge's off too.
  void theServersStartOff() {
    const owl::core::Preferences prefs(nullptr);
    QVERIFY(!prefs.scriptBridge());
    QVERIFY(prefs.bridgeAddress().isEmpty());
    QVERIFY(!prefs.debugBridge());
  }

  // Where it is, drawn once: what the user types into the script (the user,
  // 2026-12-23: "em vez de ser um token, ser um endereço de IP e uma porta").
  void switchingTheBridgeOnDrawsAnAddress() {
    owl::core::Preferences prefs(nullptr);
    QSignalSpy address_changed(&prefs,
                               &owl::core::Preferences::bridgeAddressChanged);
    prefs.setScriptBridge(true);
    QVERIFY(prefs.scriptBridge());
    const QString address = prefs.bridgeAddress();
    QVERIFY2(!owl::core::LocalAddress::parse(address).host.isEmpty(),
             qPrintable(address));
    QCOMPARE(address_changed.count(), 1);
    // Off and on again: the same address.
    prefs.setScriptBridge(false);
    prefs.setScriptBridge(true);
    QCOMPARE(prefs.bridgeAddress(), address);
    QCOMPARE(address_changed.count(), 1);
  }

  void aNewAddressReplacesTheOld() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    const QString first = prefs.bridgeAddress();
    QSignalSpy address_changed(&prefs,
                               &owl::core::Preferences::bridgeAddressChanged);
    prefs.newBridgeAddress();
    QCOMPARE(address_changed.count(), 1);
    QVERIFY(prefs.bridgeAddress() != first);
  }

  void theBridgeAndItsAddressSurviveARestart() {
    QString address;
    {
      owl::core::Preferences prefs(nullptr);
      prefs.setScriptBridge(true);
      address = prefs.bridgeAddress();
    }
    const owl::core::Preferences prefs(nullptr);
    QVERIFY(prefs.scriptBridge());
    QCOMPARE(prefs.bridgeAddress(), address);
  }

  void instanceIsTheOneAlive() {
    QVERIFY(owl::core::Preferences::instance() == nullptr);
    {
      const owl::core::Preferences prefs(nullptr);
      QCOMPARE(owl::core::Preferences::instance(), &prefs);
    }
    QVERIFY(owl::core::Preferences::instance() == nullptr);
  }

  // "system" (the phone's language) is a choice like the others: picked
  // after another, it is kept and survives a restart.
  void theSystemsLanguageIsAChoice() {
    {
      owl::core::Preferences prefs(nullptr);
      prefs.setLanguage(QStringLiteral("pt_BR"));
      QSignalSpy changed(&prefs, &owl::core::Preferences::languageChanged);
      prefs.setLanguage(QStringLiteral("system"));
      QCOMPARE(prefs.language(), QStringLiteral("system"));
      QCOMPARE(changed.count(), 1);
    }
    const owl::core::Preferences prefs(nullptr);
    QCOMPARE(prefs.language(), QStringLiteral("system"));
  }

  // The language the texts are in: a language picked is that one; "system"
  // is the phone's, English when the app has no language for it.
  void aChoiceResolvesToALanguage() {
    QCOMPARE(owl::android::app::applocale::resolve(QStringLiteral("system"),
                                                   QStringLiteral("pt-BR")),
             QStringLiteral("pt_BR"));
    QCOMPARE(owl::android::app::applocale::resolve(QStringLiteral("system"),
                                                   QStringLiteral("pt-PT")),
             QStringLiteral("pt_BR"));
    QCOMPARE(owl::android::app::applocale::resolve(QStringLiteral("system"),
                                                   QStringLiteral("en-US")),
             QStringLiteral("en"));
    QCOMPARE(owl::android::app::applocale::resolve(QStringLiteral("system"),
                                                   QStringLiteral("fr")),
             QStringLiteral("en"));
    QCOMPARE(owl::android::app::applocale::resolve(QStringLiteral("system"),
                                                   QString()),
             QStringLiteral("en"));
    QCOMPARE(owl::android::app::applocale::resolve(QStringLiteral("pt_BR"),
                                                   QStringLiteral("en-US")),
             QStringLiteral("pt_BR"));
    QCOMPARE(owl::android::app::applocale::resolve(QStringLiteral("en"),
                                                   QStringLiteral("pt-BR")),
             QStringLiteral("en"));
  }

  // Android's "App languages" tag as the app's language: any Portuguese is
  // the app's Brazilian one, any English its English, others none.
  void anAppLocaleTagIsALanguage() {
    QCOMPARE(owl::android::app::applocale::languageOf(QStringLiteral("pt-BR")),
             QStringLiteral("pt_BR"));
    QCOMPARE(owl::android::app::applocale::languageOf(QStringLiteral("pt-PT")),
             QStringLiteral("pt_BR"));
    QCOMPARE(owl::android::app::applocale::languageOf(QStringLiteral("en-US")),
             QStringLiteral("en"));
    QVERIFY(owl::android::app::applocale::languageOf(QStringLiteral("fr"))
                .isEmpty());
    QVERIFY(owl::android::app::applocale::languageOf(QString()).isEmpty());
  }
};

QTEST_MAIN(TestPreferences)
#include "tst_preferences.moc"
