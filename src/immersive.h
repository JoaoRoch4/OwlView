// SPDX-License-Identifier: BSD-3-Clause

#ifndef IMMERSIVE_H
#define IMMERSIVE_H

/**
 * The whole app on the whole screen or not (Preferences::immersive): on
 * Android FullScreen.kt hides the system bars and turns off the room Qt keeps
 * for the camera (QtCameraRoom.kt); elsewhere nothing (a desktop window has
 * no system bars of its own). The Qt window's own state goes with it
 * (Preferences::windowFullScreen, UiMain.qml).
 */
void applyImmersive(bool on);

#endif  // IMMERSIVE_H
