// SPDX-License-Identifier: BSD-3-Clause

#ifndef SERVERADDRESSES_H
#define SERVERADDRESSES_H

/**
 * @file
 * The local servers' host and ports: the script's and the debug bridge's.
 * CMake reads them too (addresses.h).
 */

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

#endif  // SERVERADDRESSES_H
