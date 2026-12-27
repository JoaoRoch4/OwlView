// SPDX-License-Identifier: BSD-3-Clause
#include "freememory.h"

#include <QLatin1StringView>
#include <charconv>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <string>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <array>

#include "addresses.h"
#endif

namespace owl::core {

namespace {

/** ApplicationExitInfo's reasons: MEMORY_LIMITER is new in 37.2, and 37
 * and 37.1 gave OTHER with the limiter in the description (the android-37
 * skill). */
constexpr int kReasonOther = 13;
constexpr int kReasonMemoryLimiter = 17;

} // namespace

qint64 memAvailableFromMeminfo(std::string_view meminfo) {
  constexpr std::string_view kKey = "MemAvailable:";
  const std::size_t at = meminfo.find(kKey);
  if (at == std::string_view::npos)
    return 0;
  std::string_view rest = meminfo.substr(at + kKey.size());
  const std::size_t digits = rest.find_first_not_of(" \t");
  if (digits == std::string_view::npos)
    return 0;
  rest.remove_prefix(digits);
  qint64 kb = 0;
  std::from_chars(rest.data(), rest.data() + rest.size(), kb);
  return kb * 1024;
}

bool isMemoryLimiterExit(int reason, const QString &description) {
  return reason == kReasonMemoryLimiter ||
         (reason == kReasonOther &&
          description.contains(QLatin1StringView("MemoryLimiter")));
}

#ifdef Q_OS_ANDROID
MemoryNow memoryNow() {
  QJniEnvironment env;
  const QJniObject values = QJniObject::callStaticObjectMethod(
      OWL_JNI_CLASS("DeviceInfo"), "memoryNow", "(Landroid/content/Context;)[J",
      QNativeInterface::QAndroidApplication::context().object());
  if (env.checkAndClearExceptions() || !values.isValid())
    return {};
  std::array<jlong, 2> two{};
  env->GetLongArrayRegion(values.object<jlongArray>(), 0, 2, two.data());
  if (env.checkAndClearExceptions())
    return {};
  return {.available = two[0], .threshold = two[1]};
}

QString lastMemoryLimiterExit() {
  QJniEnvironment env;
  const QJniObject exit = QJniObject::callStaticObjectMethod(
      OWL_JNI_CLASS("DeviceInfo"), "lastExit",
      "(Landroid/content/Context;)[Ljava/lang/String;",
      QNativeInterface::QAndroidApplication::context().object());
  if (env.checkAndClearExceptions() || !exit.isValid())
    return {};
  const auto array = exit.object<jobjectArray>();
  if (env->GetArrayLength(array) < 2)
    return {};
  const int reason =
      QJniObject::fromLocalRef(env->GetObjectArrayElement(array, 0))
          .toString()
          .toInt();
  const QString description =
      QJniObject::fromLocalRef(env->GetObjectArrayElement(array, 1)).toString();
  if (!isMemoryLimiterExit(reason, description))
    return {};
  return description.isEmpty() ? QStringLiteral("REASON_MEMORY_LIMITER")
                               : description;
}
#else
MemoryNow memoryNow() {
  std::ifstream file("/proc/meminfo");
  const std::string text{std::istreambuf_iterator<char>(file),
                         std::istreambuf_iterator<char>()};
  return {.available = memAvailableFromMeminfo(text), .threshold = 0};
}

QString lastMemoryLimiterExit() { return {}; }
#endif

} // namespace owl::core
