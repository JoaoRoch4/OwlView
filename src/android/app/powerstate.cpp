// SPDX-License-Identifier: BSD-3-Clause

#include "powerstate.h"

#include <QtGlobal>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniObject>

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
#else
bool charging() { return true; }
bool hot() { return false; }
#endif

}  // namespace owl::android::app
