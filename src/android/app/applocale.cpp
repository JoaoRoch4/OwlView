// SPDX-License-Identifier: BSD-3-Clause

#include "applocale.h"

#include <QLatin1StringView>
#include <QLocale>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

#include "addresses.h"
#endif

namespace owl::android::app::applocale {

#ifdef Q_OS_ANDROID
namespace {

constexpr char kClass[] = OWL_JNI_CLASS("AppLocale");

/**
 * A static AppLocale method taking the Context and returning a tag; none
 * when it threw.
 */
std::optional<QString> tagFrom(const char* method) {
  QJniEnvironment env;
  const QString tag =
      QJniObject::callStaticObjectMethod(
          kClass, method, "(Landroid/content/Context;)Ljava/lang/String;",
          QNativeInterface::QAndroidApplication::context().object())
          .toString();
  if (env.checkAndClearExceptions()) return std::nullopt;
  return tag;
}

}  // namespace

std::optional<QString> chosen() { return tagFrom("chosen"); }

QString device() {
  const std::optional<QString> tag = tagFrom("device");
  return tag && !tag->isEmpty() ? *tag : QLocale::system().bcp47Name();
}

void choose(const QString& tag) {
  QJniEnvironment env;
  QJniObject::callStaticMethod<void>(
      kClass, "choose", "(Landroid/content/Context;Ljava/lang/String;)V",
      QNativeInterface::QAndroidApplication::context().object(),
      QJniObject::fromString(tag).object<jstring>());
  env.checkAndClearExceptions();
}
#else
std::optional<QString> chosen() { return std::nullopt; }

void choose(const QString& tag) { Q_UNUSED(tag) }

QString device() { return QLocale::system().bcp47Name(); }
#endif

QString languageOf(const QString& tag) {
  if (tag.startsWith(QLatin1String("pt"))) return QStringLiteral("pt_BR");
  if (tag.startsWith(QLatin1String("en"))) return QStringLiteral("en");
  return {};
}

QString resolve(const QString& choice, const QString& deviceTag) {
  if (choice == QLatin1StringView("en") ||
      choice == QLatin1StringView("pt_BR")) {
    return choice;
  }
  const QString language = languageOf(deviceTag);
  return language.isEmpty() ? QStringLiteral("en") : language;
}

}  // namespace owl::android::app::applocale
