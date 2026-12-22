// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.hardware.usb.UsbManager
import android.os.Environment
import android.os.Handler
import android.os.Looper
import android.os.storage.StorageManager
import android.os.storage.StorageVolume

// The SD cards and the USB drives (OTG) plugged in, for the file browser's
// places (src/storage/volumes.cpp; the user, 2026-12-22: "pede permissao de
// media externa", "e otg"). The access to them is "All files access"
// (AppAccess.kt): Android gives a USB drive's path to no app without it.
object ExternalVolumes {
    private val MOUNTED = setOf(Environment.MEDIA_MOUNTED, Environment.MEDIA_MOUNTED_READ_ONLY)

    // Android tells apps of a card that mounts, not of a USB drive: its list
    // is read again this long after a USB device comes or goes.
    private val AFTER_USB_MS = longArrayOf(500, 2_000, 5_000, 10_000)

    // Main thread only.
    private var watching = false

    // Two lines for each: its path, then its name ("SanDisk USB drive").
    @JvmStatic
    fun list(context: Context): String =
        context.getSystemService(StorageManager::class.java).storageVolumes
            .filter { it.isRemovable && it.state in MOUNTED }
            .mapNotNull { volume ->
                volume.directory?.let {
                    "${it.path}\n${volume.getDescription(context).replace('\n', ' ')}"
                }
            }
            .joinToString("\n")

    // changed() from now on, for as long as the app runs.
    @JvmStatic
    fun watch(context: Context) {
        val app = context.applicationContext
        val main = Handler(Looper.getMainLooper())
        main.post {
            if (watching) return@post
            watching = true
            app.getSystemService(StorageManager::class.java).registerStorageVolumeCallback(
                app.mainExecutor,
                object : StorageManager.StorageVolumeCallback() {
                    override fun onStateChanged(volume: StorageVolume) = changed()
                },
            )
            val usb = object : BroadcastReceiver() {
                override fun onReceive(context: Context, intent: Intent) {
                    AFTER_USB_MS.forEach { main.postDelayed({ changed() }, it) }
                }
            }
            val filter = IntentFilter(UsbManager.ACTION_USB_DEVICE_ATTACHED)
            filter.addAction(UsbManager.ACTION_USB_DEVICE_DETACHED)
            // Android's own broadcasts: no other app sends to it.
            app.registerReceiver(usb, filter, Context.RECEIVER_NOT_EXPORTED)
        }
    }

    // Registered by src/storage/volumes.cpp before watch().
    @JvmStatic
    private external fun changed()
}
