// SPDX-License-Identifier: BSD-3-Clause

#ifndef ADDRESSES_H
#define ADDRESSES_H

/**
 * @file
 * Every address the app names, in one place (the user's request of
 * 2026-12-03, "remova completamente todos os endereços hardcoded por
 * macros"): the local servers' host and ports, the web's hosts and links,
 * the file system's paths, the resources built in, and the Android names
 * (the app's id, the Kotlin classes' package, the intent extra, the share
 * categories, the document providers, other apps). The code names these
 * macros, never the text itself; a new address goes here first.
 *
 * Macros and not constants, as the user asked and because string literals
 * join at compile time: OWL_JNI_CLASS("ReduceService") is one literal, which
 * JNI, QStringLiteral and a constexpr char array all take. And because
 * CMake reads this same file (cmake/addresses.cmake): it hands the values
 * the Kotlin and the manifest need to Gradle, which makes BuildConfig fields
 * and manifest placeholders of them (android/build.gradle.kts), so the C++,
 * the Kotlin and the manifest share one source. CMake reads a definition
 * that is one line, `#define OWL_<NAME> "text"` or `#define OWL_<NAME> 123`;
 * one made of other macros is for the C++ alone.
 *
 * Left out, as names rather than addresses: Android's and Java's own API
 * (android/net/Uri, android.intent.action.VIEW, the content scheme and its
 * tree and document segments, MIME types), the app's own file names inside
 * its folders (positions.json, thumbs/v4), and the tests' data.
 */

/** @name The local servers */
/** @{ */

/** The host both local servers listen on: only the phone reaches them. */
#define OWL_BRIDGE_HOST "127.0.0.1"
// NOLINTBEGIN(modernize-macro-to-enum): stringified below, which an enum
// can't be; and CMake reads them.
/**
 * Image Board Helper's server (ScriptBridge): the userscript's contract
 * (types/qtmediaplayer.d.ts there, src/ts/contract.d.ts here).
 */
#define OWL_BRIDGE_PORT 8745
/**
 * The debug bridge (DebugBridge, /debug/…) of the .debug app, and of the
 * Termux and desktop builds: a listener of its own beside the script's,
 * which stays on OWL_BRIDGE_PORT in every app (the user, 2026-12-08).
 */
#define OWL_DEBUG_BRIDGE_PORT 8746
/**
 * The .reldebug app's debug bridge, apart from the .debug app's: the two run
 * side by side.
 */
#define OWL_RELDEBUG_BRIDGE_PORT 8747
/**
 * The release app's debug bridge (the user, 2026-12-14: "Coloca o server de
 * debug em todas as versões"): apart from the .debug and .reldebug apps', so
 * the three run side by side.
 */
#define OWL_RELEASE_BRIDGE_PORT 8748
// NOLINTEND(modernize-macro-to-enum)

/**
 * x's expansion as a string literal: OWL_STRINGIFY(OWL_BRIDGE_PORT) is the
 * port as text.
 */
#define OWL_STRINGIFY(x) OWL_STRINGIFY_TEXT(x)
/** OWL_STRINGIFY's second step: the first one expands x. */
#define OWL_STRINGIFY_TEXT(x) #x

/** The script's server as host:port, as the user reads it. */
#define OWL_BRIDGE_ADDRESS OWL_BRIDGE_HOST ":" OWL_STRINGIFY(OWL_BRIDGE_PORT)

/** @} */

/** @name The resources built into the app */
/** @{ */

/**
 * The script server's protocol: tsc's output of src/ts/bridge.mts, built in
 * by CMakeLists.txt under the prefix /ts.
 */
#define OWL_BRIDGE_PROTOCOL ":/ts/bridge.mjs"
/**
 * A language's translations, built in by CMakeLists.txt from
 * `i18n/qtmediaplayer_<language>.ts`; %1 is the language.
 */
#define OWL_TRANSLATION_CATALOG ":/i18n/qtmediaplayer_%1.qm"
/** The app's sounds, a folder each, inside libsounds.a. */
#define OWL_SOUNDS ":/sounds/"
/** ThumbService's image provider, as main.cpp adds it to the engine. */
#define OWL_THUMB_PROVIDER "thumb"
/** A thumbnail's URL up to its source: `image://thumb/`. */
#define OWL_THUMB_URL "image://" OWL_THUMB_PROVIDER "/"
/** StripReader's image provider (a long picture's blocks), as main.cpp adds
 * it to the engine. */
#define OWL_STRIP_PROVIDER "strip"
/** A block's URL up to its source: `image://strip/`. */
#define OWL_STRIP_URL "image://" OWL_STRIP_PROVIDER "/"
/** The icons in the theme's colours, as Icons adds it to the engine. */
#define OWL_ICON_PROVIDER "icon"
/** An icon's URL up to its colours: `image://icon/`. */
#define OWL_ICON_URL "image://" OWL_ICON_PROVIDER "/"

/** @} */

/** @name Android's names */
/** @{ */

/**
 * The installed app's id, Gradle's applicationId (android/build.gradle.kts):
 * OwlView since 0.0.1 (2026-11-28; com.example.qtmediaplayer before, the
 * legacy branch's). The debuggable APKs add their suffix to it, .debug or
 * .reldebug (CMakeLists.txt). maestro reads it here too, for the package it
 * installs and opens (the user's request of 2026-12-03, "faz o maestro ler
 * os pacotes do addresses.h").
 */
#define OWL_APP_ID "com.rocha.owlview"
/**
 * The Kotlin classes' package (android/src): Gradle's namespace
 * (QT_ANDROID_PACKAGE_NAME in CMakeLists.txt) and the manifest's classes,
 * which `am start -n` names. The same text as OWL_APP_ID since 2026-12-03
 * (com.example.qtmediaplayer until then, the demo's), but not the same
 * thing: the debuggable APKs add their suffix to the id, never to this.
 */
#define OWL_JAVA_PACKAGE "com.rocha.owlview"
/**
 * OWL_JAVA_PACKAGE as JNI names it, with slashes; a static_assert below
 * keeps the two the same.
 */
#define OWL_JNI_PACKAGE "com/rocha/owlview"
/**
 * One of the app's Kotlin classes as JNI names it:
 * OWL_JNI_CLASS("AppAccess").
 */
#define OWL_JNI_CLASS(name) OWL_JNI_PACKAGE "/" name
/**
 * One of the app's Kotlin classes by its Java name, as an Intent's
 * setClassName takes it: OWL_JAVA_CLASS("TreePicker").
 */
#define OWL_JAVA_CLASS(name) OWL_JAVA_PACKAGE "." name
/**
 * The extra a link opened from Image Board Helper says what to do with
 * ("download", "reduce"; PlayerActivity.EXTRA_MODE). The old package's
 * name, and not made of OWL_JAVA_PACKAGE: it is the script's contract
 * (root CLAUDE.md), which stays when the package changes.
 */
#define OWL_EXTRA_MODE "com.example.qtmediaplayer.extra.MODE"
/**
 * The post a download from Image Board Helper is (with OWL_EXTRA_MODE
 * download or reduce): its page, its site's host and its id. The old
 * package's names, as OWL_EXTRA_MODE: the script's contract.
 */
#define OWL_EXTRA_POST_URL "com.example.qtmediaplayer.extra.POST_URL"
#define OWL_EXTRA_POST_SITE "com.example.qtmediaplayer.extra.POST_SITE"
#define OWL_EXTRA_POST_ID "com.example.qtmediaplayer.extra.POST_ID"
/**
 * The share sheet's "Play video" category (PlayerActivity's dynamic
 * shortcut). android/res/xml/shortcuts.xml names it too, a resource that
 * no placeholder reaches: cmake/addresses.cmake checks that it does.
 */
#define OWL_CATEGORY_SHARE_PLAY "com.rocha.owlview.category.SHARE_PLAY"
/** The share sheet's "Download video" category, the same way. */
#define OWL_CATEGORY_SHARE_DOWNLOAD "com.rocha.owlview.category.SHARE_DOWNLOAD"
/**
 * Android's external storage documents provider (the Files app's): the
 * phone's storage as trees and documents.
 */
#define OWL_STORAGE_AUTHORITY "com.android.externalstorage.documents"
/**
 * Its document ids for the phone's own storage start with this, as in
 * "primary:Movies"; an SD card's start with the card's volume id.
 */
#define OWL_STORAGE_PRIMARY "primary:"
/**
 * Termux's documents provider (the file browser's Termux place), named in
 * the manifest's queries too; its document ids are absolute paths.
 */
#define OWL_TERMUX_AUTHORITY "com.termux.documents"
/** Termux's home, the root of its provider. */
#define OWL_TERMUX_HOME "/data/data/com.termux/files/home"
/** Shizuku's app (AppAccess.kt), opened when its service isn't running. */
#define OWL_SHIZUKU_PACKAGE "moe.shizuku.privileged.api"
/**
 * Firefox, where Image Board Helper's userscript runs: the server's
 * notification opens it (BridgeService.kt), named in the manifest's queries
 * too.
 */
#define OWL_FIREFOX_PACKAGE "org.mozilla.firefox"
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

/** @} */

/** @name The file system */
/** @{ */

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

/** @} */

/** @name The web */
/** @{ */

/**
 * The app's own XMP namespace (TagFile), for what dc: has no field for. A
 * name, never fetched; the files already tagged carry it, so it stays.
 */
#define OWL_XMP_NAMESPACE "https://qtmediaplayer.local/ns/1.0/"
/**
 * YouTube's site, with its subdomains (yt-dlp's attempts; the manifest's
 * filter of YouTube links).
 */
#define OWL_YOUTUBE_HOST "youtube.com"
/** YouTube's short links. */
#define OWL_YOUTUBE_SHORT_HOST "youtu.be"
/** YouTube Music, which the manifest's filter names on its own. */
#define OWL_YOUTUBE_MUSIC_HOST "music." OWL_YOUTUBE_HOST
/**
 * The sites whose video pages the manifest offers to open (Android's "Open by
 * default"), each played through yt-dlp like a YouTube link (2026-12-15, the
 * user's request: "o app abre muito mais do que só o YouTube"). Only a
 * manifest placeholder: X (Twitter's new name).
 */
#define OWL_X_HOST "x.com"
/** Twitter's old host, still in shared links. */
#define OWL_TWITTER_HOST "twitter.com"
/** Instagram. */
#define OWL_INSTAGRAM_HOST "instagram.com"
/** TikTok. */
#define OWL_TIKTOK_HOST "tiktok.com"
/** Reddit. */
#define OWL_REDDIT_HOST "reddit.com"
/** Reddit's video host (`v.redd.it/<id>`). */
#define OWL_REDDIT_VIDEO_HOST "v.redd.it"
/** Vimeo. */
#define OWL_VIMEO_HOST "vimeo.com"
/** Dailymotion. */
#define OWL_DAILYMOTION_HOST "dailymotion.com"
/** Dailymotion's short links. */
#define OWL_DAILYMOTION_SHORT_HOST "dai.ly"
/** Twitch. */
#define OWL_TWITCH_HOST "twitch.tv"
/** Bilibili. */
#define OWL_BILIBILI_HOST "bilibili.com"
/** Bilibili's short links. */
#define OWL_BILIBILI_SHORT_HOST "b23.tv"
/**
 * The boards Image Board Helper names by site in a title such as
 * `rule34 <post>`: rule34's host.
 */
#define OWL_RULE34_HOST "rule34.xxx"
/** Gelbooru's host. */
#define OWL_GELBOORU_HOST "gelbooru.com"
/** Safebooru's host. */
#define OWL_SAFEBOORU_HOST "safebooru.org"
/** A board post's page (Gelbooru 0.2's): %1 is the host, %2 the post's id. */
#define OWL_BOARD_POST_URL "https://%1/index.php?page=post&s=view&id=%2"
/**
 * rule34's API (Gelbooru 0.2's `dapi`), which gives a post's tags with
 * their types (tagapi.h).
 */
#define OWL_RULE34_API_URL "https://api." OWL_RULE34_HOST "/index.php"
/** Where the icons come from (Settings, Credits), and their creators'. */
#define OWL_SVG_REPO_URL "https://www.svgrepo.com"
/** Phosphor Icons' repository, with the licence. */
#define OWL_PHOSPHOR_URL "https://github.com/phosphor-icons/core"
/** The app's own repository, and its library's. */
#define OWL_PROJECT_URL "https://github.com/JoaoRoch4/OwlView"
#define OWL_STL_URL "https://github.com/JoaoRoch4/owl-stl"
/** Qt's: the example the app started from, and its source. */
#define OWL_QT_DEMO_URL "https://github.com/qt/qtdoc"
#define OWL_QT_SOURCE_URL "https://github.com/qt"
/** The sounds' authors: their names go after it. */
#define OWL_PIXABAY_USER_URL "https://pixabay.com/users/"
/**
 * What the APK carries beside vcpkg's libraries, whose pages come from
 * vcpkg itself (cmake/credits.cmake).
 */
#define OWL_YTDLP_SOURCE_URL "https://github.com/yt-dlp/yt-dlp"
#define OWL_GALLERYDL_SOURCE_URL "https://github.com/mikf/gallery-dl"
#define OWL_YTDL_ANDROID_URL "https://github.com/JunkFood02/youtubedl-android"
#define OWL_PYTHON_SOURCE_URL "https://github.com/python/cpython"
#define OWL_REQUESTS_URL "https://github.com/psf/requests"
#define OWL_URLLIB3_URL "https://github.com/urllib3/urllib3"
#define OWL_IDNA_URL "https://github.com/kjd/idna"
#define OWL_CHARSET_NORMALIZER_URL "https://github.com/jawah/charset_normalizer"
#define OWL_CERTIFI_URL "https://github.com/certifi/python-certifi"
#define OWL_ANDROIDX_SOURCE_URL "https://github.com/androidx/androidx"
#define OWL_KOTLIN_SOURCE_URL "https://github.com/JetBrains/kotlin"
#define OWL_SHIZUKU_SOURCE_URL "https://github.com/RikkaApps/Shizuku-API"
/** Whose the tools, the languages and the formats are (Credits::owners()). */
#define OWL_GOOGLE_OPEN_URL "https://opensource.google"
#define OWL_MICROSOFT_OPEN_URL "https://opensource.microsoft.com"
#define OWL_LLVM_URL "https://github.com/llvm/llvm-project"
#define OWL_QT_URL "https://www.qt.io"
#define OWL_JAVA_URL "https://www.oracle.com/java/"
#define OWL_KOTLIN_FOUNDATION_URL "https://kotlinfoundation.org"
#define OWL_PYTHON_URL "https://www.python.org"
#define OWL_ISOCPP_URL "https://isocpp.org"
#define OWL_KHRONOS_URL "https://www.khronos.org"
#define OWL_LUNARG_URL "https://www.lunarg.com"
#define OWL_LINUX_URL "https://www.kernel.org"
#define OWL_GNU_URL "https://www.gnu.org"
#define OWL_MINGW_URL "https://www.mingw-w64.org"
#define OWL_XORG_URL "https://www.x.org"
#define OWL_WAYLAND_URL "https://wayland.freedesktop.org"
#define OWL_KDE_URL "https://kde.org"
#define OWL_GNOME_URL "https://www.gnome.org"
#define OWL_FFMPEG_URL "https://ffmpeg.org"
#define OWL_VIDEOLAN_URL "https://www.videolan.org"
#define OWL_MPV_URL "https://mpv.io"
#define OWL_LIBPLACEBO_URL "https://libplacebo.org"
#define OWL_PYPI_URL "https://pypi.org"
#define OWL_PIP_URL "https://pip.pypa.io"
#define OWL_MAVEN_URL "https://maven.apache.org"
#define OWL_MAVEN_CENTRAL_URL "https://central.sonatype.com"
#define OWL_ANTHROPIC_URL "https://www.anthropic.com"
#define OWL_AOMEDIA_URL "https://aomedia.org"
#define OWL_XIPH_URL "https://xiph.org"
#define OWL_ARM_URL "https://www.arm.com"
#define OWL_KITWARE_URL "https://cmake.org"
#define OWL_NINJA_URL "https://ninja-build.org"
#define OWL_CCACHE_URL "https://ccache.dev"
#define OWL_NASM_URL "https://www.nasm.us"
#define OWL_GRADLE_URL "https://gradle.org"
#define OWL_NODE_URL "https://nodejs.org"
#define OWL_DOXYGEN_URL "https://www.doxygen.nl"
#define OWL_MESA_URL "https://www.mesa3d.org"
#define OWL_TERMUX_URL "https://termux.dev"
#define OWL_FEDORA_URL "https://fedoraproject.org"
#define OWL_UBUNTU_URL "https://ubuntu.com"
/** What youtubedl-android and gallery-dl bring into the APK. */
#define OWL_TERMUX_PACKAGES_URL "https://github.com/termux/termux-packages"
#define OWL_QUICKJS_URL "https://github.com/bellard/quickjs"
#define OWL_MUTAGEN_URL "https://github.com/quodlibet/mutagen"
#define OWL_PYCRYPTODOME_URL "https://github.com/Legrandin/pycryptodome"
#define OWL_COMMONS_COMPRESS_URL "https://github.com/apache/commons-compress"
#define OWL_COMMONS_IO_URL "https://github.com/apache/commons-io"
#define OWL_JACKSON_URL "https://github.com/FasterXML/jackson"
#define OWL_COROUTINES_URL "https://github.com/Kotlin/kotlinx.coroutines"
#define OWL_SERIALIZATION_URL "https://github.com/Kotlin/kotlinx.serialization"
#define OWL_XZ_JAVA_URL "https://github.com/tukaani-project/xz-java"
/** Where the credits and the licences are built in (cmake/credits.cmake). */
#define OWL_CREDITS_FOLDER ":/credits/"

/** @} */

#ifdef __cplusplus
#include <cstddef>
#include <string_view>

// The checks of the macros above, at compile time.
namespace owl::core::addresses {

/**
 * Whether slashed is dotted with each '.' a '/' (a package and its JNI
 * form).
 */
consteval bool sameJavaPackage(std::string_view dotted,
                               std::string_view slashed) {
  if (dotted.size() != slashed.size()) return false;
  for (std::size_t i = 0; i < dotted.size(); ++i) {
    if ((dotted[i] == '.' ? '/' : dotted[i]) != slashed[i]) return false;
  }
  return true;
}

static_assert(sameJavaPackage(OWL_JAVA_PACKAGE, OWL_JNI_PACKAGE),
              "OWL_JNI_PACKAGE is OWL_JAVA_PACKAGE with slashes");

}  // namespace owl::core::addresses
#endif

#endif  // ADDRESSES_H
