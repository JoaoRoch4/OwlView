// SPDX-License-Identifier: BSD-3-Clause

#include "applocale.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace applocale {

#ifdef Q_OS_ANDROID
namespace {

constexpr char kClass[] = "com/example/qtmediaplayer/AppLocale";

}  // namespace

QString chosen() {
  QJniEnvironment env;
  const QString tag =
      QJniObject::callStaticObjectMethod(
          kClass, "chosen", "(Landroid/content/Context;)Ljava/lang/String;",
          QNativeInterface::QAndroidApplication::context().object())
          .toString();
  return env.checkAndClearExceptions() ? QString() : tag;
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
QString chosen() { return {}; }

void choose(const QString& tag) { Q_UNUSED(tag) }
#endif

QString languageOf(const QString& tag) {
  if (tag.startsWith(QLatin1String("pt"))) return QStringLiteral("pt_BR");
  if (tag.startsWith(QLatin1String("en"))) return QStringLiteral("en");
  return {};
}

}  // namespace applocale
