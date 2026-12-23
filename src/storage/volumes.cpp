// SPDX-License-Identifier: BSD-3-Clause

#include "volumes.h"

#include <QStringList>

#ifdef Q_OS_ANDROID
#include <jni.h>
#include <unistd.h>

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QMetaObject>
#include <algorithm>
#include <bit>
#include <vector>

#include "addresses.h"
#endif

namespace owl::storage::volumes {

#ifdef Q_OS_ANDROID
namespace {

/** android/src/com/rocha/owlview/ExternalVolumes.kt. */
constexpr char kVolumes[] = OWL_JNI_CLASS("ExternalVolumes");

/**
 * AID_EXTERNAL_STORAGE (Process.EXTERNAL_STORAGE_GID), the group of the
 * folders in /mnt/media_rw.
 */
constexpr gid_t kExternalStorageGroup = 1077;

/** ExternalVolumes.changed(), on Android's main thread. */
void onChanged(JNIEnv* /*env*/, jclass /*volumes*/) {
  QMetaObject::invokeMethod(&Watcher::instance(), &Watcher::changed,
                            Qt::QueuedConnection);
}

}  // namespace
#endif

QList<Volume> parse(const QString& said) {
  const QStringList lines = said.split(u'\n');
  QList<Volume> volumes;
  for (qsizetype at = 0; at + 1 < lines.size(); at += 2) {
    const QString& path = lines.at(at);
    if (path.isEmpty()) continue;
    // A drive without a name goes by its folder's, its id.
    const QString& name = lines.at(at + 1);
    volumes.append(
        {name.isEmpty() ? path.mid(path.lastIndexOf(u'/') + 1) : name, path});
  }
  return volumes;
}

QList<Volume> mounted() {
#ifdef Q_OS_ANDROID
  QJniEnvironment env;
  const QString said =
      QJniObject::callStaticObjectMethod(
          kVolumes, "list", "(Landroid/content/Context;)Ljava/lang/String;",
          QNativeInterface::QAndroidApplication::context().object())
          .toString();
  if (env.checkAndClearExceptions()) return {};
  return parse(said);
#else
  return {};
#endif
}

bool processOpensDrives() {
#ifdef Q_OS_ANDROID
  const int count = getgroups(0, nullptr);
  if (count <= 0) return false;
  std::vector<gid_t> groups(static_cast<size_t>(count));
  return getgroups(count, groups.data()) == count &&
         std::ranges::contains(groups, kExternalStorageGroup);
#else
  return false;
#endif
}

Watcher& Watcher::instance() {
  static Watcher watcher;
  return watcher;
}

Watcher::Watcher() {
#ifdef Q_OS_ANDROID
  QJniEnvironment env;
  // JNI's void*.
  auto* const native = std::bit_cast<void*>(&onChanged);
  if (!env.registerNativeMethods(kVolumes, {{"changed", "()V", native}})) {
    return;
  }
  QJniObject::callStaticMethod<void>(
      kVolumes, "watch", "(Landroid/content/Context;)V",
      QNativeInterface::QAndroidApplication::context().object());
  env.checkAndClearExceptions();
#endif
}

}  // namespace owl::storage::volumes

#include "moc_volumes.cpp"  // IWYU pragma: keep
