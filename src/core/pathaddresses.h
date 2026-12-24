// SPDX-License-Identifier: BSD-3-Clause

#ifndef PATHADDRESSES_H
#define PATHADDRESSES_H

/**
 * @file
 * The file system's paths: the shared storage's folders, the kernel's files,
 * the CA certificates and youtubedl-android's folders. CMake reads them too
 * (addresses.h).
 */

/**
 * What a path holds when it is in an app's own folder of the shared storage,
 * where the log goes (LogFile).
 */
#define OWL_ANDROID_APP_DATA "/Android/data/"
/**
 * The shared storage's folder downloaded videos go to until the user picks
 * one, as Android's own apps keep them; below the storage's root.
 */
#define OWL_MOVIES_FOLDER "/Movies"
/** The shared storage's folder for downloaded pictures, the same way. */
#define OWL_PICTURES_FOLDER "/Pictures"
/**
 * The shared storage's folder of the conversions to 1080p (ReduceManager's
 * own folder), below the storage's root.
 */
#define OWL_REDUCED_FOLDER "Movies/Reduzidos"
/** Where the exported log goes, in the storage (LogModel::exportLog). */
#define OWL_DOWNLOAD_FOLDER "Download"

/** The process's memory, in pages (MemoryCare). */
#define OWL_PROC_STATM "/proc/self/statm"
/** The process's status, a figure per line (DebugBridge). */
#define OWL_PROC_STATUS "/proc/self/status"
/** The process's mappings, a block per region (MemoryCare's dump). */
#define OWL_PROC_SMAPS "/proc/self/smaps"
/** The CPU's cores, as the kernel describes them. */
#define OWL_CPUINFO "/proc/cpuinfo"
/** A core's top speed in kHz; %1 is its number. */
#define OWL_CPU_TOP_SPEED \
  "/sys/devices/system/cpu/cpu%1/cpufreq/cpuinfo_max_freq"
/** A core's speed now, in kHz; %1 is its number. */
#define OWL_CPU_SPEED_NOW \
  "/sys/devices/system/cpu/cpu%1/cpufreq/scaling_cur_freq"
/** The system's memory, a figure per line (the video's statistics). */
#define OWL_MEMINFO "/proc/meminfo"
/** Android's log reader, which the shell and every app have (Logcat). */
#define OWL_LOGCAT "/system/bin/logcat"
/** libcurl's CA certificates on Android: the updatable ones, Conscrypt's. */
#define OWL_CA_FOLDER_CONSCRYPT "/apex/com.android.conscrypt/cacerts"
/** libcurl's CA certificates on an Android without Conscrypt's. */
#define OWL_CA_FOLDER_SYSTEM "/system/etc/security/cacerts"
/**
 * A CA bundle below a Unix prefix: Termux's (libcurl, off Android) and
 * youtubedl-android's Python (GalleryDl.kt).
 */
#define OWL_PREFIX_CA_BUNDLE "/etc/tls/cert.pem"
/** The libraries below a Unix prefix (GalleryDl.kt's Python). */
#define OWL_PREFIX_LIBRARIES "/lib"
/** libcurl's CA bundle on Fedora. */
#define OWL_CA_BUNDLE_FEDORA "/etc/pki/tls/certs/ca-bundle.crt"
/** libcurl's CA bundle on Debian and Ubuntu. */
#define OWL_CA_BUNDLE_DEBIAN "/etc/ssl/certs/ca-certificates.crt"
/**
 * youtubedl-android's Python, which it unpacks in the app's no-backup
 * folder; gallery-dl runs on it too (GalleryDl.kt).
 */
#define OWL_PYTHON_HOME "youtubedl-android/packages/python/usr"
/**
 * The yt-dlp youtubedl-android extracts there from the APK (`res/raw/ytdlp`,
 * built by `cmake/ytdlp_zipapp.py`), only when it is missing (ytdlp.cpp).
 */
#define OWL_YTDLP_UNPACKED "youtubedl-android/yt-dlp/yt-dlp"
/**
 * The FFmpeg youtubedl-android unpacked there for yt-dlp until 0.1.123, some
 * 78 MB: yt-dlp uses the player's now (ffmpeglauncher.cpp), and a phone that
 * had the older app drops it (ytdlp.cpp).
 */
#define OWL_OLD_FFMPEG_UNPACKED "youtubedl-android/packages/ffmpeg"

#endif  // PATHADDRESSES_H
