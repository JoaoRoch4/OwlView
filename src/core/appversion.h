// SPDX-License-Identifier: BSD-3-Clause

#ifndef APPVERSION_H
#define APPVERSION_H

#include <QString>

#include "inforows.h"

/**
 * @file
 * The app's version (the user's request of 2026-11-28: from 0.0.90, one
 * step up with every change): VERSION at the repository's root, read at
 * configure time (cmake/appversion.cmake). It is the APK's versionName,
 * QCoreApplication's applicationVersion (main.cpp), the log's first line
 * (logfile.h) and the info card's App section (MediaInfo).
 */
namespace owl::core::appversion {

/** "0.0.90". */
QString version();
/**
 * Android's versionCode for version ("major.minor.patch"): major × 1000000
 * + minor × 1000 + patch, as cmake/appversion.cmake sets it, so a later
 * version always has a larger one; -1 when version isn't one (or minor or
 * patch is past 999).
 */
int code(const QString& version);
/** The info card's App section: version, already worded. */
owl::presentation::ui::InfoSection section(const QString& version);

}  // namespace owl::core::appversion

#endif  // APPVERSION_H
