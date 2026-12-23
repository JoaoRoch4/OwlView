// SPDX-License-Identifier: BSD-3-Clause

#ifndef APPTRANSLATOR_H
#define APPTRANSLATOR_H

#include <owl/async/errand.h>

#include <QMetaObject>
#include <QObject>
#include <QString>
#include <QTranslator>

namespace owl::core {
class Preferences;
}  // namespace owl::core
class QQmlEngine;

namespace owl::presentation::ui {

/**
 * The app's texts in Preferences::language, "system" being the phone's
 * (applocale::resolve). They come from the translation of
 * `i18n/qtmediaplayer_<language>.ts`, built into the app as
 * `:/i18n/qtmediaplayer_<language>.qm` (none for "en", the language the
 * texts are written in). Applied at once, and again
 * whenever languageChanged comes (the settings panel, or Android's "App
 * languages" adopted when the app returns to the front): the engine then
 * evaluates every qsTr() binding again, so the switch needs no restart. With
 * "system", the phone's language is read again whenever the app comes back
 * to the front. Texts C++ already handed over (a download's state line, a
 * list's title) change when they are next made.
 */
class AppTranslator {
 public:
  /** Both must outlive this. */
  AppTranslator(owl::core::Preferences& preferences, QQmlEngine& engine);
  ~AppTranslator();
  AppTranslator(const AppTranslator&) = delete;
  AppTranslator& operator=(const AppTranslator&) = delete;

  /** The language whose translation is installed ("en" for none). */
  QString language() const { return language_; }

  /**
   * The resource of language's translation (":/i18n/qtmediaplayer_pt_BR.qm"),
   * or empty for "en".
   */
  static QString catalogOf(const QString& language);

 private:
  /** The language again; "system" once Android has said which it is. */
  void follow();
  void apply(const QString& language);

  owl::core::Preferences& preferences_;
  QQmlEngine& engine_;
  QTranslator translator_;
  QString language_ = QStringLiteral("en");
  QMetaObject::Connection connection_;
  QMetaObject::Connection active_;
  QObject context_;                              /**< The answers' thread. */
  owl::async::Errand errand_{"device-language"}; /**< Last: joined first. */
};

}  // namespace owl::presentation::ui

#endif  // APPTRANSLATOR_H
