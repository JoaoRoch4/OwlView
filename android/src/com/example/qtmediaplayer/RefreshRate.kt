// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer

import android.app.Activity
import android.view.Display
import kotlin.math.abs

// The window's refresh rate (src/screenrate.cpp), in Kotlin with the rest of
// the screen's code since 2026-11-28 (the user's request: "reescreve a parte
// visual toda em kotlin"; FullScreen.kt is the other half). The app writes
// no rate in its code (the user's rule of 2026-11-16): ScreenRate chooses
// among the display's own.
object RefreshRate {
    // The display's refresh rates at its resolution (its modes).
    @JvmStatic
    fun refreshRates(activity: Activity): FloatArray {
        val display = activity.display ?: return FloatArray(0)
        val current = display.mode
        return display.supportedModes
            .filter { sameSize(it, current) }
            .map { it.refreshRate }
            .toFloatArray()
    }

    // The window's display mode at hz (one of refreshRates()), or Android's
    // own choice for 0: the screen's rate (ScreenRate), the interface at the
    // phone's own and a video alone in step with its frames.
    @JvmStatic
    fun setRefreshRate(activity: Activity, hz: Float) {
        activity.runOnUiThread {
            val display = activity.display ?: return@runOnUiThread
            val current = display.mode
            val id = if (hz > 0) {
                display.supportedModes.firstOrNull {
                    sameSize(it, current) && abs(it.refreshRate - hz) < 0.5f
                }?.modeId ?: 0
            } else {
                0
            }
            val window = activity.window
            val params = window.attributes
            if (params.preferredDisplayModeId == id) return@runOnUiThread
            params.preferredDisplayModeId = id
            window.attributes = params
        }
    }

    // The same resolution: a mode of another one would rescale the screen.
    private fun sameSize(mode: Display.Mode, other: Display.Mode): Boolean =
        mode.physicalWidth == other.physicalWidth &&
            mode.physicalHeight == other.physicalHeight
}
