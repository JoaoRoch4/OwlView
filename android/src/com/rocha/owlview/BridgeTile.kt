// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.Activity
import android.app.PendingIntent
import android.content.Intent
import android.os.Handler
import android.os.Looper
import android.os.PowerManager
import android.service.quicksettings.Tile
import android.service.quicksettings.TileService
import java.lang.ref.WeakReference

// Image Board Helper's server as a tile of the quick settings, by the
// flashlight's (the user, 2026-12-23: "Faz o server o ibh ser um titulo igual
// lanterna. Só na versao release": the manifest switches it on in the release
// alone, build.gradle.kts's bridgeTile). It shows whether the server listens
// (src/android/app/bridgetile.cpp tells it), and a tap switches it.
//
// The server is the app's (Qt's), so there is none without the app: with it
// in the background the tap is all, and closed, the tap opens it, it switches
// the server on and goes back where the user was.
class BridgeTile : TileService() {
    companion object {
        private val main = Handler(Looper.getMainLooper())

        // The server listens. False in a process Android started for the tile
        // alone, which is right: there is no server in it.
        @Volatile
        private var listening = false

        // The app was opened by a tap: for the C++ to take, once.
        @Volatile
        private var opened = false

        // The app that waits for the service to go back (leave()). Android's
        // main thread's alone.
        private var leaving: WeakReference<Activity>? = null

        // The tile on the screen now, if it is.
        @Volatile
        private var visible: BridgeTile? = null

        // Registered by src/android/app/bridgetile.cpp.
        @JvmStatic
        private external fun switchServer(on: Boolean)

        // The server's notification has the same switch (BridgeService.kt);
        // false in a process with no Qt.
        fun switchOff(): Boolean = try {
            switchServer(false)
            true
        } catch (_: UnsatisfiedLinkError) {
            false
        }

        @JvmStatic
        fun show(on: Boolean) {
            listening = on
            main.post { visible?.draw() }
        }

        @JvmStatic
        fun takeOpened(): Boolean = opened.also { opened = false }

        @JvmStatic
        fun leave(activity: Activity) {
            main.post {
                if (BridgeService.running) {
                    activity.moveTaskToBack(true)
                } else {
                    leaving = WeakReference(activity)
                }
            }
        }

        // BridgeService, in the foreground: the app can leave it.
        fun serviceRuns() {
            leaving?.get()?.moveTaskToBack(true)
            leaving = null
        }
    }

    override fun onStartListening() {
        visible = this
        draw()
    }

    override fun onStopListening() {
        visible = null
    }

    override fun onDestroy() {
        if (visible === this) visible = null
        super.onDestroy()
    }

    override fun onClick() {
        // From the background Android lets only an app out of the battery
        // optimization start the service that keeps the server answering.
        val on = !listening
        val free = getSystemService(PowerManager::class.java)
            .isIgnoringBatteryOptimizations(packageName)
        if (!on || free) {
            try {
                switchServer(on)
                return
            } catch (_: UnsatisfiedLinkError) {
                // No Qt in this process: the app is closed.
                if (!on) return
            }
        }
        opened = true
        startActivityAndCollapse(
            PendingIntent.getActivity(
                this,
                0,
                Intent(this, PlayerActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK),
                PendingIntent.FLAG_IMMUTABLE,
            ),
        )
    }

    private fun draw() {
        val tile = qsTile ?: return
        tile.state = if (listening) Tile.STATE_ACTIVE else Tile.STATE_INACTIVE
        tile.updateTile()
    }
}
