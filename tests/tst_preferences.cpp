// SPDX-License-Identifier: BSD-3-Clause

#include <QSettings>
#include <QSignalSpy>
#include <QString>
#include <QTest>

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
    const Preferences prefs;
    QVERIFY(prefs.resume());
    QVERIFY(prefs.keepScreenOn());
    QVERIFY(prefs.offerReduce());
    QCOMPARE(prefs.holdSeconds(), 0.6);
    QCOMPARE(prefs.reduceDestination(), Preferences::AskEachTime);
    QCOMPARE(prefs.language(), QStringLiteral("en"));
    // A hold plays the video, as the Image Board Helper's (2026-11-16),
    // muted.
    QCOMPARE(prefs.holdPreview(), Preferences::Play);
    QVERIFY(!prefs.previewSound());
    QCOMPARE(prefs.controlsStyle(), Preferences::Bar);
  }

  // The user's choice: Play only while the main video doesn't play.
  void previewPlaysOnlyWithPlayAndTheMainPaused() {
    Preferences prefs;
    QVERIFY(prefs.previewPlays(false));
    QVERIFY(!prefs.previewPlays(true));
    prefs.setHoldPreview(Preferences::Slides);
    QVERIFY(!prefs.previewPlays(false));
  }

  void holdSecondsRejectsOtherValues() {
    Preferences prefs;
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
      Preferences prefs;
      prefs.setResume(false);
      prefs.setKeepScreenOn(false);
      prefs.setHoldSeconds(1.0);
      prefs.setOfferReduce(false);
      prefs.setReduceDestination(Preferences::OwnFolder);
      prefs.setLanguage(QStringLiteral("pt_BR"));
      prefs.setHoldPreview(Preferences::Slides);
      prefs.setPreviewSound(true);
      prefs.setControlsStyle(Preferences::Floating);
    }
    const Preferences prefs;
    QVERIFY(!prefs.resume());
    QVERIFY(!prefs.keepScreenOn());
    QCOMPARE(prefs.holdSeconds(), 1.0);
    QVERIFY(!prefs.offerReduce());
    QCOMPARE(prefs.reduceDestination(), Preferences::OwnFolder);
    QCOMPARE(prefs.language(), QStringLiteral("pt_BR"));
    QCOMPARE(prefs.holdPreview(), Preferences::Slides);
    QVERIFY(prefs.previewSound());
    QCOMPARE(prefs.controlsStyle(), Preferences::Floating);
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
      settings.setValue(QStringLiteral("prefs/language"), QStringLiteral("xx"));
      settings.sync();
    }
    Preferences prefs;
    QCOMPARE(prefs.holdSeconds(), 0.6);
    QCOMPARE(prefs.reduceDestination(), Preferences::AskEachTime);
    QCOMPARE(prefs.language(), QStringLiteral("en"));
    QCOMPARE(prefs.controlsStyle(), Preferences::Bar);
    // And are refused when set.
    QSignalSpy changed(&prefs, &Preferences::languageChanged);
    prefs.setLanguage(QStringLiteral("fr"));
    prefs.setReduceDestination(static_cast<Preferences::ReduceDestination>(7));
    QCOMPARE(prefs.language(), QStringLiteral("en"));
    QCOMPARE(prefs.reduceDestination(), Preferences::AskEachTime);
    QCOMPARE(changed.count(), 0);
  }

  void instanceIsTheOneAlive() {
    QVERIFY(Preferences::instance() == nullptr);
    {
      const Preferences prefs;
      QCOMPARE(Preferences::instance(), &prefs);
    }
    QVERIFY(Preferences::instance() == nullptr);
  }
};

QTEST_MAIN(TestPreferences)
#include "tst_preferences.moc"
