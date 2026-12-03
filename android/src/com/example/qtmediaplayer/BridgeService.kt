// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.content.pm.ServiceInfo
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.util.Log

// Keeps Image Board Helper's server answering while the app is in the
// background (src/bridgeserver.cpp calls the companion's @JvmStatic
// functions, static methods of BridgeService, through JNI): a foreground
// service of type specialUse with an ongoing notification, so Android doesn't
// kill the app (lmkd takes cached apps first) while the user is in Firefox
// and the userscript calls 127.0.0.1:8745. On while the settings switch the
// server on. The notification says what the last request did and when
// (update()). No wake lock: the server only waits, and DownloadService and
// ReduceService hold their own while they work.
class BridgeService : Service() {
    companion object {
        private const val TAG = "BridgeService"
        private const val CHANNEL = "bridge"
        private const val NOTIFICATION = 4

        // Where the server listens (OWL_BRIDGE_HOST and OWL_BRIDGE_PORT of
        // src/core/addresses.h), the text until the app says what it did.
        private val ADDRESS = "${BuildConfig.OWL_BRIDGE_HOST}:${BuildConfig.OWL_BRIDGE_PORT}"

        // In the foreground with its notification. Read and written on the
        // main thread only (update() posts there), so a late update can't
        // post the notification again after the service went.
        private var shown = false

        // From the app on screen: Android refuses to start a foreground
        // service from the background. when: the last contact, in ms since
        // the epoch (0 for none). False when it refused all the same.
        @JvmStatic
        fun start(context: Context, title: String?, text: String?, `when`: Long): Boolean {
            val intent = Intent(context, BridgeService::class.java)
                .putExtra("title", title)
                .putExtra("text", text)
                .putExtra("when", `when`)
            return try {
                context.startForegroundService(intent)
                true
            } catch (e: RuntimeException) {
                // ForegroundServiceStartNotAllowedException (the app left the
                // screen meanwhile) or SecurityException.
                Log.w(TAG, "not started: $e")
                false
            }
        }

        // The notification's new text, from any thread and with the app in
        // the background (where a new start() would be refused): the same
        // id, so it replaces the old one. Nothing once the service is gone.
        @JvmStatic
        fun update(context: Context, title: String?, text: String?, `when`: Long) {
            val app = context.applicationContext
            Handler(Looper.getMainLooper()).post {
                if (!shown) return@post
                app.getSystemService(NotificationManager::class.java)
                    ?.notify(NOTIFICATION, build(app, title, text, `when`))
            }
        }

        @JvmStatic
        fun stop(context: Context) {
            context.stopService(Intent(context, BridgeService::class.java))
        }

        // The APK's version name, for the server's status; empty if unknown.
        @JvmStatic
        fun versionName(context: Context): String =
            try {
                context.packageManager.getPackageInfo(context.packageName, 0).versionName ?: ""
            } catch (_: PackageManager.NameNotFoundException) {
                ""
            }

        private fun build(context: Context, title: String?, text: String?, `when`: Long): Notification {
            val manager = context.getSystemService(NotificationManager::class.java)
            if (manager != null && manager.getNotificationChannel(CHANNEL) == null) {
                manager.createNotificationChannel(
                    NotificationChannel(
                        CHANNEL,
                        "Image Board Helper server",
                        NotificationManager.IMPORTANCE_LOW,
                    ),
                )
            }
            val tap = context.packageManager.getLaunchIntentForPackage(context.packageName)?.let {
                PendingIntent.getActivity(context, 0, it, PendingIntent.FLAG_IMMUTABLE)
            }
            val builder = Notification.Builder(context, CHANNEL)
                .setSmallIcon(android.R.drawable.stat_sys_download_done)
                .setContentTitle(title)
                .setContentText(text)
                .setContentIntent(tap)
                .setCategory(Notification.CATEGORY_SERVICE)
                .setOngoing(true)
                .setOnlyAlertOnce(true)
            // The last contact, which Android shows as "2 min"; none before one.
            if (`when` > 0) {
                builder.setWhen(`when`).setShowWhen(true)
            } else {
                builder.setShowWhen(false)
            }
            return builder.build()
        }
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val title = intent?.getStringExtra("title")
        val text = intent?.getStringExtra("text")
        val `when` = intent?.getLongExtra("when", 0) ?: 0
        try {
            startForeground(
                NOTIFICATION,
                build(this, title ?: "Image Board Helper", text ?: ADDRESS, `when`),
                ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE,
            )
            shown = true
        } catch (e: RuntimeException) {
            // The app went to the background between start() and here:
            // Android refuses, and an exception here would end the app.
            Log.w(TAG, "startForeground refused: $e")
            stopSelf()
        }
        // Killed with the app, it has nothing to come back for.
        return START_NOT_STICKY
    }

    override fun onDestroy() {
        // The notification goes with the service; no update brings it back.
        shown = false
        super.onDestroy()
    }

    override fun onBind(intent: Intent?): IBinder? = null
}
