// SPDX-License-Identifier: BSD-3-Clause

#include "powerstate.h"

#include <QtGlobal>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <array>

#include "addresses.h"
#endif

namespace owl::android::app {

#ifdef Q_OS_ANDROID
namespace {

bool ask(const char* question) {
  const QJniObject context(
      QNativeInterface::QAndroidApplication::context().object());
  return QJniObject::callStaticMethod<jboolean>(
             OWL_JNI_CLASS("PowerState"), question,
             "(Landroid/content/Context;)Z", context.object()) != JNI_FALSE;
}

}  // namespace

bool charging() { return ask("charging"); }
bool hot() { return ask("hot"); }

std::optional<Battery> battery() {
  // PowerState.battery(): the charge, tenths of a degree, the thermal status.
  std::array<jint, 3> said{-1, -1, -1};
  const QJniObject context(
      QNativeInterface::QAndroidApplication::context().object());
  const QJniObject answer = QJniObject::callStaticObjectMethod(
      OWL_JNI_CLASS("PowerState"), "battery", "(Landroid/content/Context;)[I",
      context.object());
  QJniEnvironment env;
  if (env.checkAndClearExceptions() || !answer.isValid()) return std::nullopt;
  env->GetIntArrayRegion(answer.object<jintArray>(), 0,
                         static_cast<jsize>(said.size()), said.data());
  if (env.checkAndClearExceptions()) return std::nullopt;
  constexpr double kTenths = 10;
  constexpr jint kModerate = 2;  // PowerManager.THERMAL_STATUS_MODERATE
  return Battery{.percent = said[0],
                 .celsius = said[1] > 0 ? said[1] / kTenths : 0,
                 .held_back = said[2] >= kModerate};
}
#else
bool charging() { return true; }
bool hot() { return false; }
std::optional<Battery> battery() { return std::nullopt; }
#endif

}  // namespace owl::android::app
