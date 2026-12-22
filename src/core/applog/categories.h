// SPDX-License-Identifier: BSD-3-Clause
#ifndef OWL_CORE_APPLOG_CATEGORIES_H
#define OWL_CORE_APPLOG_CATEGORIES_H

#include <owl/external/qt/log/category.h>

/**
 * @file
 * The app's log categories, one per part of src/ that logs: objects, not
 * Qt's Q_LOGGING_CATEGORY macro (the user, 2026-12-14: "sem macros"), each
 * with a level of its own that changes at run time.
 */

namespace owl::core::applog {

using Category = owl::external::qt::log::Category;

inline constinit Category kApp("owl.app");         /**< main, app exit. */
inline constinit Category kAndroid("owl.android"); /**< JNI, Android. */
/** Android's own lines of this app (Logcat). */
inline constinit Category kLogcat("owl.android.logcat");
inline constinit Category kBridge("owl.bridge");   /**< The servers. */
inline constinit Category kWeb("owl.web");         /**< yt-dlp, links. */
inline constinit Category kCore("owl.core");       /**< State files, options. */
inline constinit Category kJobs("owl.jobs");       /**< Downloads, scans. */
inline constinit Category kLibrary("owl.library"); /**< Database, tags, home. */
inline constinit Category kMedia("owl.media");     /**< Thumbs, playback. */
inline constinit Category kUi("owl.ui");           /**< Presentation. */
inline constinit Category kStorage("owl.storage"); /**< Files, trash. */
/** What the app runs on (deviceinfo.h): a run's first lines. */
inline constinit Category kDevice("owl.device");
inline constinit Category kCommand("owl.command"); /**< Typed commands. */
/** The Image Board Helper's own log, sent to the app (POST /v1/log). */
inline constinit Category kIbhScript("owl.bridge.ibh.script");

}  // namespace owl::core::applog

#endif  // OWL_CORE_APPLOG_CATEGORIES_H
