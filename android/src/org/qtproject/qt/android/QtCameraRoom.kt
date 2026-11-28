// SPDX-License-Identifier: BSD-3-Clause

// In Qt's package on purpose: QtRootLayout and its setContentInsetEnabled()
// are package-private in Qt6Android.jar, and Kotlin reaches Java's package
// members from a file of the same package (one class loader in the APK).
// A Qt upgrade that renames them fails this build, not the app at run time.
package org.qtproject.qt.android

import android.app.Activity

// The room Qt keeps clear for the camera (QtMediaPlayer, 2026-11-28, the
// user's request): with edge-to-edge enforced (target 35 and up), Qt's root
// layout sets its margins to the insets of the system bars *and* of the
// display cutout while the window is in its normal state, so even with the
// bars hidden a band stayed by the camera. FullScreen.kt turns it off for the
// whole app on the whole screen; Qt's own showNormal() turns it back on.
object QtCameraRoom {
    @JvmStatic
    fun keep(activity: Activity, keep: Boolean) {
        QtRootLayout.findIn(activity)?.setContentInsetEnabled(keep)
    }
}
