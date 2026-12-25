// SPDX-License-Identifier: BSD-3-Clause

#ifndef SERVERADDRESSES_H
#define SERVERADDRESSES_H

/**
 * @file
 * The local servers' host. Their ports, and the hosts of those switched on in
 * the settings, are drawn (localaddress.h).
 * CMake reads them too (addresses.h).
 */

/**
 * The host only the phone reaches: --debug-bridge's, the tests', and where the
 * app finds the phone's own ADB (AdbLink.kt).
 */
#define OWL_BRIDGE_HOST "127.0.0.1"

#endif  // SERVERADDRESSES_H
