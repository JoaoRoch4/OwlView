// SPDX-License-Identifier: BSD-3-Clause

#include "apptranslator.h"

#include <owl/external/qt/async/async.h>

#include <QCoreApplication>
#include <QDebug>
#include <QGuiApplication>
#include <QLatin1StringView>
#include <QObject>
#include <QQmlEngine>

#include "applocale.h"
#include "applogcalls.h"
#include "preferences.h"
#include "resourceaddresses.h"

namespace owl::presentation::ui {

namespace {

/** Preferences::language's choice of the phone's own. */
constexpr QLatin1StringView kSystem("system");

}  // namespace

AppTranslator::AppTranslator(owl::core::Preferences& preferences,
                             QQmlEngine& engine)
    : preferences_(preferences), engine_(engine) {
  // Android is waited for only here, before the first screen, which is
  // written in it. The value, not a signal: Preferences may have changed it
  // while it was made (adoptAppLocale), before anyone listened.
  apply(owl::android::app::applocale::resolve(
      preferences_.language(), preferences_.language() == kSystem
                                   ? owl::android::app::applocale::device()
                                   : QString()));
  connection_ =
      QObject::connect(&preferences, &owl::core::Preferences::languageChanged,
                       &engine, [this] { follow(); });
  // With the phone's language chosen, a change in the phone's settings
  // shows when the app comes back to the front (apply() does nothing when
  // the language is the same).
  if (const auto* app =
          qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
    active_ = QObject::connect(app, &QGuiApplication::applicationStateChanged,
                               &engine, [this](Qt::ApplicationState state) {
                                 if (state == Qt::ApplicationActive) follow();
                               });
  }
}

AppTranslator::~AppTranslator() {
  QObject::disconnect(connection_);
  QObject::disconnect(active_);
  QCoreApplication::removeTranslator(&translator_);
}

void AppTranslator::follow() {
  const QString choice = preferences_.language();
  if (choice != kSystem) {
    apply(owl::android::app::applocale::resolve(choice, QString()));
    return;
  }
  // "system" is the phone's language now.
  owl::external::qt::async::run(errand_, &context_,
                                &owl::android::app::applocale::device,
                                [this](const QString& tag) {
                                  // The choice as it is when the answer comes.
                                  apply(owl::android::app::applocale::resolve(
                                      preferences_.language(), tag));
                                });
}

QString AppTranslator::catalogOf(const QString& language) {
  if (language.isEmpty() || language == QLatin1StringView("en")) return {};
  return QStringLiteral(OWL_TRANSLATION_CATALOG).arg(language);
}

void AppTranslator::apply(const QString& language) {
  if (language == language_) return;
  QCoreApplication::removeTranslator(&translator_);
  language_ = QStringLiteral("en");
  const QString catalog = catalogOf(language);
  if (!catalog.isEmpty()) {
    if (translator_.load(catalog) &&
        QCoreApplication::installTranslator(&translator_)) {
      language_ = language;
    } else {
      owl::core::applog::warning(owl::core::applog::kUi,
                                 "translation: couldn't load {}", catalog);
    }
  }
  // Every qsTr() binding again, in the new language.
  engine_.retranslate();
}

}  // namespace owl::presentation::ui
