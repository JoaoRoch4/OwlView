// SPDX-License-Identifier: BSD-3-Clause

#ifndef IMMERSIVE_H
#define IMMERSIVE_H

// The whole app on the whole screen or not (Preferences::immersive): on
// Android FullScreen.kt hides the system bars and takes the camera's cutout;
// elsewhere nothing (a desktop window has no system bars of its own).
void applyImmersive(bool on);

#endif  // IMMERSIVE_H
