// SPDX-License-Identifier: BSD-3-Clause

#ifndef ADDRESSES_H
#define ADDRESSES_H

/**
 * @file
 * The app's own names on Android: its id, the Kotlin classes' package, the
 * intent extras, the share categories, the document providers, other apps.
 * No address is written anywhere but in these headers, one per subject
 * (the user's request of 2026-12-03, "remova completamente todos os
 * endereços hardcoded por macros"); a new address goes in one of them first:
 *
 * - addresses.h, this one;
 * - serveraddresses.h: the local servers' host and ports;
 * - pathaddresses.h: the file system's paths;
 * - webaddresses.h: the web's hosts and links;
 * - resourceaddresses.h: what is built into the app (`:/…`, `image://…`);
 * - creditlinks.h: the links the Credits show.
 *
 * They were one file until 2026-12-23, which 45 of the app's 165 sources
 * included and nearly every change touched (the user: "separa o addresses.h
 * por assunto"): each edit compiled them all again. Include the one whose
 * macro is used.
 *
 * Macros and not constants, as the user asked and because string literals
 * join at compile time: OWL_JNI_CLASS("ReduceService") is one literal, which
 * JNI, QStringLiteral and a constexpr char array all take. And because
 * CMake reads the first four (cmake/addresses.cmake): it hands their values
 * to Gradle, which makes BuildConfig fields and manifest placeholders of
 * them (android/build.gradle.kts), so the C++, the Kotlin and the manifest
 * share one source. CMake reads a definition that is one line,
 * `#define OWL_<NAME> "text"` or `#define OWL_<NAME> 123`; one made of other
 * macros is for the C++ alone. An edit of those four configures again and
 * compiles the Kotlin: what only the C++ uses goes in the last two.
 *
 * Left out, as names rather than addresses: Android's and Java's own API
 * (android/net/Uri, android.intent.action.VIEW, the content scheme and its
 * tree and document segments, MIME types), the app's own file names inside
 * its folders (positions.json, thumbs/v4), and the tests' data.
 */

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
/** Where a notification's tap leads in the app (Notices.kt). */
#define OWL_EXTRA_PLACE "com.rocha.owlview.extra.PLACE"
/**
 * The type of a link Image Board Helper sends to this app: one entry takes it
 * (the manifest's PlayerActivity), where a video's type finds two, to watch
 * and to download.
 */
#define OWL_LINK_TYPE "application/vnd.rocha.owlview.link"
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
