// SPDX-License-Identifier: BSD-3-Clause
#include "pythonlaunch.h"

#include <QByteArray>
#include <string>

#include "pathaddresses.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

#include "addresses.h"
#endif

namespace owl::connection::python {

namespace {

std::string text(const QString &s) { return s.toStdString(); }

} // namespace

owl::async::process_spec ytDlpSpec(const PythonPaths &paths,
                                   const QStringList &options, const QUrl &url,
                                   const QString &id) {
  const QString packages =
      paths.noBackupFilesDir + QStringLiteral("/youtubedl-android/packages");
  const QString home = packages + QStringLiteral("/python/usr");
  owl::async::process_spec spec;
  spec.id = text(id);
  spec.name = kYtDlpName;
  spec.program = text(paths.nativeLibraryDir + QStringLiteral("/libpython.so"));
  // youtubedl-android's YoutubeDLRequest.buildCommand(): its own options,
  // then the app's (customCommandList), then the link.
  spec.args = {
      text(paths.noBackupFilesDir + QStringLiteral("/" OWL_YTDLP_UNPACKED)),
      "--no-cache-dir",
      "--js-runtimes",
      text(QStringLiteral("quickjs:") + paths.nativeLibraryDir +
           QStringLiteral("/libqjs.so")),
      "--ffmpeg-location",
      text(paths.nativeLibraryDir + QStringLiteral("/libffmpeg.so"))};
  for (const QString &option : options)
    spec.args.push_back(text(option));
  spec.args.push_back(text(url.toString(QUrl::FullyEncoded)));
  // YoutubeDL.executeImpl()'s environment, over the app's.
  spec.env = {
      "LD_LIBRARY_PATH=" + text(home + QStringLiteral("/lib:") + packages +
                                QStringLiteral("/ffmpeg/usr/lib:") + packages +
                                QStringLiteral("/aria2c/usr/lib")),
      "SSL_CERT_FILE=" + text(home + QStringLiteral(OWL_PREFIX_CA_BUNDLE)),
      "PATH=" + qgetenv("PATH").toStdString() + ":" +
          text(paths.nativeLibraryDir),
      "PYTHONHOME=" + text(home),
      "HOME=" + text(home),
      "TMPDIR=" + text(paths.cacheDir)};
  return spec;
}

owl::async::process_spec galleryDlSpec(const PythonPaths &paths,
                                       const QString &zip,
                                       const QStringList &args,
                                       const QString &id) {
  const QString home =
      paths.noBackupFilesDir + QStringLiteral("/" OWL_PYTHON_HOME);
  owl::async::process_spec spec;
  spec.id = text(id);
  spec.name = kGalleryDlName;
  spec.program = text(paths.nativeLibraryDir + QStringLiteral("/libpython.so"));
  spec.args = {"-m", "gallery_dl"};
  for (const QString &arg : args)
    spec.args.push_back(text(arg));
  // What GalleryDl.kt put over the app's environment.
  spec.env = {
      "LD_LIBRARY_PATH=" + text(home + QStringLiteral(OWL_PREFIX_LIBRARIES)),
      "SSL_CERT_FILE=" + text(home + QStringLiteral(OWL_PREFIX_CA_BUNDLE)),
      "PYTHONHOME=" + text(home),
      "HOME=" + text(home),
      "TMPDIR=" + text(paths.cacheDir),
      "PYTHONPATH=" + text(zip)};
  // Its stderr with its stdout, as redirectErrorStream(true) did.
  spec.merge_err = true;
  return spec;
}

#ifdef Q_OS_ANDROID
PythonPaths pythonPaths() {
  // Asked once: the folders don't move while the app runs.
  static const PythonPaths kept = [] {
    QJniEnvironment env;
    const QJniObject array = QJniObject::callStaticObjectMethod(
        OWL_JNI_CLASS("PythonPaths"), "of",
        "(Landroid/content/Context;)[Ljava/lang/String;",
        QNativeInterface::QAndroidApplication::context().object());
    if (env.checkAndClearExceptions() || !array.isValid())
      return PythonPaths{};
    const auto at = [&](jsize i) {
      return QJniObject::fromLocalRef(
                 env->GetObjectArrayElement(array.object<jobjectArray>(), i))
          .toString();
    };
    return PythonPaths{.nativeLibraryDir = at(0),
                       .noBackupFilesDir = at(1),
                       .cacheDir = at(2)};
  }();
  return kept;
}
#else
PythonPaths pythonPaths() { return {}; }
#endif

} // namespace owl::connection::python
