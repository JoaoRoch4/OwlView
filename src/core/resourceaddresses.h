// SPDX-License-Identifier: BSD-3-Clause

#ifndef RESOURCEADDRESSES_H
#define RESOURCEADDRESSES_H

/**
 * @file
 * The resources built into the app and its image providers. For the C++
 * alone: CMake doesn't read this file (addresses.h).
 */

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
/** The emoji that stand for a name (src/presentation/ui/emoji/). */
#define OWL_EMOJI_FONT ":/fonts/owl-emoji.ttf"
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
/** SeekPreview's image provider (the frame under the finger), as main.cpp adds
 * it to the engine. */
#define OWL_SEEK_PROVIDER "seek"
/** A frame's URL up to its number: `image://seek/`. */
#define OWL_SEEK_URL "image://" OWL_SEEK_PROVIDER "/"
/** The icons in the theme's colours, as Icons adds it to the engine. */
#define OWL_ICON_PROVIDER "icon"
/** An icon's URL up to its colours: `image://icon/`. */
#define OWL_ICON_URL "image://" OWL_ICON_PROVIDER "/"
/** Where the credits and the licences are built in (cmake/credits.cmake). */
#define OWL_CREDITS_FOLDER ":/credits/"

#endif  // RESOURCEADDRESSES_H
