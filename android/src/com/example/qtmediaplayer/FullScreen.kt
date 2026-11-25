// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer

import android.app.Activity
import android.view.WindowManager
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat

// The whole app on the whole screen (Preferences::immersive, Settings →
// Appearance; the user's request of 2026-11-25): the system bars hidden,
// back for a moment with a swipe from the edge, and the window into the
// camera's cutout on the short edges. Applied when the choice changes, and
// again whenever the window gets the focus back: Android shows the bars on
// its own then (a dialog, the notification shade, another app).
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
        val window = activity.window
        val controller = WindowCompat.getInsetsController(window, window.decorView)
        val attributes = window.attributes
        if (wanted) {
            controller.systemBarsBehavior =
                WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            controller.hide(WindowInsetsCompat.Type.systemBars())
            attributes.layoutInDisplayCutoutMode =
                WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
        } else {
            controller.show(WindowInsetsCompat.Type.systemBars())
            attributes.layoutInDisplayCutoutMode =
                WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_DEFAULT
        }
        window.attributes = attributes
    }
}
