// SPDX-License-Identifier: BSD-3-Clause
#ifndef PYTHONLAUNCH_H
#define PYTHONLAUNCH_H

#include <owl/async/process.h>

#include <QString>
#include <QStringList>
#include <QUrl>

/**
 * @file
 * The commands the app opens its two Pythons with, for owl::async::process
 * (the user, 2026-12-27: "a e b em owl::async::process"). On Android both run
 * on youtubedl-android's Python: yt-dlp exactly as youtubedl-android 0.18.1
 * opened it (YoutubeDL.executeImpl and YoutubeDLRequest.buildCommand), and
 * gallery-dl as GalleryDl.kt did, with the app's zip on its PYTHONPATH. Pure:
 * the folders come in PythonPaths.
 */
namespace owl::connection::python {

/** The app's folders the Pythons live in (Context's, on Android). */
struct PythonPaths {
  QString
      nativeLibraryDir; /**< The APK's .so files: libpython.so, libqjs.so. */
  QString noBackupFilesDir; /**< Where youtubedl-android unpacks Python. */
  QString cacheDir;         /**< The Pythons' TMPDIR. */
};

/** Their names in owl::async::processes(). */
inline constexpr char kYtDlpName[] = "yt-dlp";
inline constexpr char kGalleryDlName[] = "gallery-dl";

/**
 * yt-dlp on url with options, as id. The library's options come before the
 * app's (yt-dlp keeps the last of each, so the app's win, as they did); the
 * environment goes over the app's.
 */
owl::async::process_spec ytDlpSpec(const PythonPaths& paths,
                                   const QStringList& options, const QUrl& url,
                                   const QString& id);

/** gallery-dl (python -m gallery_dl, from zip) with args, as id; its stderr
 * goes with its stdout. */
owl::async::process_spec galleryDlSpec(const PythonPaths& paths,
                                       const QString& zip,
                                       const QStringList& args,
                                       const QString& id);

/** The app's folders, on Android (PythonPaths.kt, asked once); empty
 * elsewhere. */
PythonPaths pythonPaths();

}  // namespace owl::connection::python

#endif  // PYTHONLAUNCH_H
