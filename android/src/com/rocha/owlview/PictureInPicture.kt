// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.Activity
import android.app.PictureInPictureParams
import android.content.Context
import android.content.pm.PackageManager
import android.graphics.Rect
import android.util.Log
import android.util.Rational

// The video in a small window over the other apps (src/android/screen/
// pictureinpicture.cpp; the user, 2026-12-24: "Faz o pip do owlview").
// Android enters it as the user leaves the app, when set() said so, and draws
// the previous, play/pause and next of the app's media session on it
// (PlaybackService.kt): no buttons of its own here.
object PictureInPicture {
    private const val TAG = "OwlView"

    // The activity is stopped: a small window that ends then was closed by its
    // X; one that ends with the activity started grew back into the app.
    private var stopped = false

    // Registered by PictureInPicture (pictureinpicture.cpp).
    @JvmStatic
    private external fun changed(active: Boolean, closed: Boolean)

    @JvmStatic
    fun available(context: Context): Boolean =
        context.packageManager.hasSystemFeature(PackageManager.FEATURE_PICTURE_IN_PICTURE)

    // automatic: leaving the app enters it; enter: now. The video's shape, and
    // where it is on the screen (no width: unknown), which is what shrinks.
    @JvmStatic
    fun set(
        activity: Activity,
        automatic: Boolean,
        enter: Boolean,
        shapeWidth: Int,
        shapeHeight: Int,
        x: Int,
        y: Int,
        width: Int,
        height: Int,
    ) {
        activity.runOnUiThread {
            val params = PictureInPictureParams.Builder()
                .setAutoEnterEnabled(automatic)
                .setSeamlessResizeEnabled(true)
                .setAspectRatio(Rational(shapeWidth, shapeHeight))
                .setSourceRectHint(if (width > 0) Rect(x, y, x + width, y + height) else null)
                .build()
            try {
                if (!enter) {
                    activity.setPictureInPictureParams(params)
                } else if (!activity.enterPictureInPictureMode(params)) {
                    // Switched off for the app in Android's settings.
                    Log.w(TAG, "picture-in-picture: Android didn't enter it")
                }
            } catch (e: IllegalStateException) {
                Log.w(TAG, "picture-in-picture: $e")
            } catch (e: IllegalArgumentException) {
                Log.w(TAG, "picture-in-picture: $e")
            }
        }
    }

    // PlayerActivity's onStart, onStop and onPictureInPictureModeChanged.
    fun activityStarted() {
        stopped = false
    }

    fun activityStopped() {
        stopped = true
    }

    fun modeChanged(activity: Activity, active: Boolean) {
        // The window's own light would be the whole screen's, over another app.
        if (active) ScreenLight.drop(activity)
        try {
            changed(active, !active && stopped)
        } catch (_: UnsatisfiedLinkError) {
            // Not registered yet: the QML hasn't loaded.
        }
    }
}
