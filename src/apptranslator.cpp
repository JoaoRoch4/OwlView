// SPDX-License-Identifier: BSD-3-Clause

#include "apptranslator.h"

#include <QCoreApplication>
#include <QDebug>
#include <QLatin1StringView>
#include <QObject>
#include <QQmlEngine>

#include "preferences.h"

AppTranslator::AppTranslator(Preferences& preferences, QQmlEngine& engine)
    : engine_(engine) {
  // The value, not a signal: Preferences may have changed it while it was
  // made (adoptAppLocale), before anyone listened.
  apply(preferences.language());
  connection_ =
      QObject::connect(&preferences, &Preferences::languageChanged, &engine,
                       [this, &preferences] { apply(preferences.language()); });
}

AppTranslator::~AppTranslator() {
  QObject::disconnect(connection_);
  QCoreApplication::removeTranslator(&translator_);
}

QString AppTranslator::catalogOf(const QString& language) {
  if (language.isEmpty() || language == QLatin1StringView("en")) return {};
  return QStringLiteral(":/i18n/qtmediaplayer_%1.qm").arg(language);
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
      qWarning() << "translation: couldn't load" << catalog;
    }
  }
  // Every qsTr() binding again, in the new language.
  engine_.retranslate();
}
