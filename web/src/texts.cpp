// SPDX-License-Identifier: BSD-3-Clause

#include "texts.h"

#include <QCoreApplication>
#include <QFile>
#include <QLocale>
#include <QQmlEngine>
#include <QXmlStreamReader>

#include "preferences.h"

namespace owl::shell {

namespace {

QString keyOf(const QString& context, const QString& source,
              const QString& note) {
  return context + QChar(1) + source + QChar(1) + note;
}

}  // namespace

Texts::Texts(owl::core::Preferences& preferences, QQmlEngine& engine)
    : preferences_(preferences), engine_(engine) {
  load();
  follow();
  connection_ = connect(&preferences, &owl::core::Preferences::languageChanged,
                        &engine, [this] { follow(); });
}

Texts::~Texts() {
  disconnect(connection_);
  QCoreApplication::removeTranslator(this);
}

void Texts::load() {
  QFile file(QStringLiteral(":/i18n/qtmediaplayer_pt_BR.ts"));
  if (!file.open(QIODevice::ReadOnly)) {
    qWarning("the shell: no translation");
    return;
  }
  QXmlStreamReader xml(&file);
  QString context;
  QString source;
  QString note;
  while (!xml.atEnd()) {
    if (xml.readNext() != QXmlStreamReader::StartElement) continue;
    if (xml.name() == QLatin1StringView("name")) {
      context = xml.readElementText();
    } else if (xml.name() == QLatin1StringView("message")) {
      source.clear();
      note.clear();
    } else if (xml.name() == QLatin1StringView("source")) {
      source = xml.readElementText();
    } else if (xml.name() == QLatin1StringView("comment")) {
      note = xml.readElementText();
    } else if (xml.name() == QLatin1StringView("translation")) {
      QStringList forms;
      QString whole;
      while (!(xml.readNext() == QXmlStreamReader::EndElement &&
               xml.name() == QLatin1StringView("translation"))) {
        if (xml.atEnd()) break;
        if (xml.isStartElement()) {
          forms.append(xml.readElementText());
        } else if (xml.isCharacters()) {
          whole += xml.text();
        }
      }
      if (forms.isEmpty() && !whole.isEmpty()) forms.append(whole);
      if (!forms.isEmpty()) texts_.insert(keyOf(context, source, note), forms);
    }
  }
}

void Texts::follow() {
  const QString choice = preferences_.language();
  const bool on = choice == QLatin1StringView("pt_BR") ||
                  (choice == QLatin1StringView("system") &&
                   QLocale::system().language() == QLocale::Portuguese);
  if (on == on_) return;
  on_ = on;
  if (on) {
    QCoreApplication::installTranslator(this);
  } else {
    QCoreApplication::removeTranslator(this);
  }
  engine_.retranslate();
}

QString Texts::translate(const char* context, const char* source,
                         const char* note, int n) const {
  const QStringList forms =
      texts_.value(keyOf(QString::fromUtf8(context), QString::fromUtf8(source),
                         QString::fromUtf8(note)));
  // Portuguese's singular is one or none.
  if (forms.isEmpty()) return {};
  return forms.at(n >= 0 && n <= 1 ? 0 : forms.size() - 1);
}

}  // namespace owl::shell
