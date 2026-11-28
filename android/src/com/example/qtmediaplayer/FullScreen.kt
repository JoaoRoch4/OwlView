// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer

import android.app.Activity
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import org.qtproject.qt.android.QtCameraRoom

// The whole app on the whole screen (Preferences::immersive, Settings →
// Appearance; the user's requests of 2026-11-25 and 2026-11-28): the system
// bars hidden, back for a moment with a swipe from the edge, and nothing kept
// clear for the camera. Applied when the choice changes, once the Qt window
// has drawn its first frame (main.cpp: Qt shows its window in the normal
// state, which brings the bars and the camera's room back), and whenever the
// window gets the focus back: Android shows the bars on its own then (a
// dialog, the notification shade, another app).
//
// The window already reaches into the cutout: an app targeting 35 and up has
// LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS forced on non-floating windows
// (Android 15's behaviour changes), whatever layoutInDisplayCutoutMode says.
// What kept the band was Qt's root layout, its margins the cutout's inset
// (QtCameraRoom). While this is on, the QML keeps the Qt window in its full
// screen state too (Preferences::windowFullScreen): its showNormal() would
// show the bars and keep the room again, and its own lifecycle re-asserts
// only the full screen state.
object FullScreen {
    @Volatile
    private var wanted = false

    // From C++ (immersive.cpp), any thread.
    @JvmStatic
    fun set(activity: Activity, on: Boolean) {
        wanted = on
        activity.runOnUiThread { apply(activity) }
    }

    // PlayerActivity.onWindowFocusChanged(true).
    @JvmStatic
    fun reapply(activity: Activity) {
        apply(activity)
    }

    private fun apply(activity: Activity) {
        val window = activity.window ?: return
        val decor = window.decorView
        val controller = WindowCompat.getInsetsController(window, decor)
        if (wanted) {
            controller.systemBarsBehavior =
                WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            controller.hide(WindowInsetsCompat.Type.systemBars())
        } else {
            controller.systemBarsBehavior =
                WindowInsetsControllerCompat.BEHAVIOR_DEFAULT
            controller.show(WindowInsetsCompat.Type.systemBars())
        }
        QtCameraRoom.keep(activity, !wanted)
        // Qt's layouts and its safe area (QML's SafeArea) read them again.
        decor.post { decor.requestApplyInsets() }
    }
}
