// SPDX-License-Identifier: BSD-3-Clause

#include "systemreports.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <bit>

#include "addresses.h"
#endif

namespace owl::connection::bridge::systemreports {

#ifdef Q_OS_ANDROID

namespace {

/** android/src/com/rocha/owlview/SystemReports.kt. */
constexpr char kReports[] = OWL_JNI_CLASS("SystemReports");

}  // namespace

QString missing() {
  QJniEnvironment env;
  const QString why =
      QJniObject::callStaticObjectMethod(
          kReports, "missing", "(Landroid/content/Context;)Ljava/lang/String;",
          QNativeInterface::QAndroidApplication::context().object())
          .toString();
  return env.checkAndClearExceptions()
             ? QStringLiteral("neither ADB nor Shizuku answered")
             : why;
}

QByteArray read(const QString& name) {
  QJniEnvironment env;
  const QJniObject said = QJniObject::callStaticObjectMethod(
      kReports, "read", "(Landroid/content/Context;Ljava/lang/String;)[B",
      QNativeInterface::QAndroidApplication::context().object(),
      QJniObject::fromString(name).object<jstring>());
  if (env.checkAndClearExceptions() || !said.isValid()) {
    return "(neither ADB nor Shizuku gave a report)\n";
  }
  auto* const bytes = said.object<jbyteArray>();
  const jsize size = env->GetArrayLength(bytes);
  QByteArray text(size, Qt::Uninitialized);
  // JNI's jbyte is a signed char.
  env->GetByteArrayRegion(bytes, 0, size, std::bit_cast<jbyte*>(text.data()));
  return text;
}

void stop() {
  QJniEnvironment env;
  QJniObject::callStaticMethod<void>(kReports, "stop", "()V");
  env.checkAndClearExceptions();
}

#else

QString missing() { return QStringLiteral("only Android has a shell to ask"); }

QByteArray read(const QString& name) {
  return "(no shell to ask for " + name.toUtf8() + ")\n";
}

void stop() {}

#endif

}  // namespace owl::connection::bridge::systemreports
