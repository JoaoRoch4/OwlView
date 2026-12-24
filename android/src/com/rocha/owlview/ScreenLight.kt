// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.Activity
import android.content.res.Resources
import android.provider.Settings
import android.view.WindowManager

// The screen's light while the app is on it (src/android/screen/
// screenbrightness.cpp; the user, 2026-12-23: "faz o app controlar o brilho
// do celular"): the window's own, which Android applies to the whole screen
// and drops when the app leaves it. The phone's setting is never written.
object ScreenLight {
    private const val PHONE = WindowManager.LayoutParams.BRIGHTNESS_OVERRIDE_NONE

    // The phone's setting as the window lost the focus (the shade came down).
    private var before = 0

    // From 0 to 1: the window's, or the phone's while it has none.
    @JvmStatic
    fun now(activity: Activity): Float {
        val own = activity.window.attributes.screenBrightness
        if (own >= 0) return own
        return (phone(activity).toFloat() / most()).coerceIn(0f, 1f)
    }

    @JvmStatic
    fun set(activity: Activity, light: Float) {
        activity.runOnUiThread { apply(activity, light) }
    }

    // Back to the phone's (PictureInPicture.kt), on Android's main thread.
    fun drop(activity: Activity) {
        if (activity.window.attributes.screenBrightness >= 0) apply(activity, PHONE)
    }

    // PlayerActivity.onWindowFocusChanged: Android's slider, in the shade,
    // does nothing over a window with a light of its own. Moved, it has the
    // last word: the window goes back to the phone's.
    fun focusChanged(activity: Activity, hasFocus: Boolean) {
        if (activity.window.attributes.screenBrightness < 0) return
        if (!hasFocus) {
            before = phone(activity)
        } else if (phone(activity) != before) {
            apply(activity, PHONE)
        }
    }

    private fun apply(activity: Activity, light: Float) {
        activity.window.attributes =
            activity.window.attributes.apply { screenBrightness = light }
    }

    private fun phone(activity: Activity): Int =
        Settings.System.getInt(activity.contentResolver, Settings.System.SCREEN_BRIGHTNESS, 128)

    // The setting's largest value: 255, but some makers count further, and
    // say so in Android's own resources.
    private fun most(): Int {
        val system = Resources.getSystem()
        val id = system.getIdentifier("config_screenBrightnessSettingMaximum", "integer", "android")
        return if (id != 0) maxOf(1, system.getInteger(id)) else 255
    }
}
