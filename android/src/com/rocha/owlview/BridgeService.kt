// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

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
import java.io.FileDescriptor
import java.io.PrintWriter

// Keeps Image Board Helper's server answering while the app is in the
// background (src/bridgeserver.cpp calls the companion's @JvmStatic
// functions, static methods of BridgeService, through JNI): a foreground
// service of type specialUse with an ongoing notification, so Android doesn't
// kill the app (lmkd takes cached apps first) while the user is in Firefox
// and the userscript calls 127.0.0.1:8745. On while the settings switch the
// server on. The notification says what the last request did and when
// (update()), and the token while the script hasn't got past it. Two actions
// (the user, 2026-12-07): Firefox, where the script runs and its panel takes
// the token, and Close, which ends the whole app (AppExit.kt). No wake lock:
// the server only waits, and DownloadService and ReduceService hold their own
// while they work.
class BridgeService : Service() {
    companion object {
        private const val TAG = "BridgeService"
        private const val CHANNEL = "bridge"
        private const val NOTIFICATION = 4

        // The Close action's intent, back to this service.
        private const val CLOSE = "close"

        // Each action's PendingIntent has a request code of its own, or the
        // second would replace the first.
        private const val REQUEST_FIREFOX = 1
        private const val REQUEST_CLOSE = 2

        // Where the server listens (OWL_BRIDGE_HOST and OWL_BRIDGE_PORT of
        // src/core/addresses.h), the text until the app says what it did.
        private val ADDRESS = "${BuildConfig.OWL_BRIDGE_HOST}:${BuildConfig.OWL_BRIDGE_PORT}"

        // In the foreground with its notification. Read and written on the
        // main thread only (update() posts there), so a late update can't
        // post the notification again after the service went.
        private var shown = false

        // What dumpsys prints while the debug bridge listens, set by the app
        // (src/connection/bridge/bridgeserver.cpp): "agent <host>:<port>
        // token=<token>", or empty. How agents find the app by themselves,
        // in every app (the user, 2026-12-14: "deixa a porta visível para os
        // agentes já se comunicarem sozinhos", "Coloca o server de debug em
        // todas as versões"): only the shell (adb, rish) may run dumpsys,
        // which needs the DUMP permission, so no other app reads the token.
        // Volatile: dump() runs on a binder thread.
        @Volatile
        private var agentLine = ""

        @JvmStatic
        fun setAgent(line: String) {
            agentLine = line
        }

        // From the app on screen: Android refuses to start a foreground
        // service from the background. when: the last contact, in ms since
        // the epoch (0 for none). open and close: the actions' labels, in the
        // app's language (the C++'s tr()). False when it refused all the same.
        @JvmStatic
        fun start(
            context: Context,
            title: String?,
            text: String?,
            `when`: Long,
            open: String?,
            close: String?,
        ): Boolean {
            val intent = Intent(context, BridgeService::class.java)
                .putExtra("title", title)
                .putExtra("text", text)
                .putExtra("when", `when`)
                .putExtra("open", open)
                .putExtra("close", close)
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
        fun update(
            context: Context,
            title: String?,
            text: String?,
            `when`: Long,
            open: String?,
            close: String?,
        ) {
            val app = context.applicationContext
            Handler(Looper.getMainLooper()).post {
                if (!shown) return@post
                app.getSystemService(NotificationManager::class.java)
                    ?.notify(NOTIFICATION, build(app, title, text, `when`, open, close))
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

        private fun build(
            context: Context,
            title: String?,
            text: String?,
            `when`: Long,
            open: String?,
            close: String?,
        ): Notification {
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
                // The whole text when pulled down: the token at the end
                // doesn't fit in one line.
                .setStyle(Notification.BigTextStyle().bigText(text))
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
            firefoxAction(context, open)?.let(builder::addAction)
            if (close != null) {
                // Back to this service (onStartCommand()), which is running
                // while its notification shows.
                val intent = Intent(context, BridgeService::class.java).setAction(CLOSE)
                val pending = PendingIntent.getService(
                    context,
                    REQUEST_CLOSE,
                    intent,
                    PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
                )
                builder.addAction(Notification.Action.Builder(null, close, pending).build())
            }
            return builder.build()
        }

        // Firefox, where the userscript runs (its panel takes the token), on
        // the tab the user left: its launcher's intent, which brings its task
        // back. An activity's PendingIntent, started by Android itself:
        // Android 12 and later refuse an activity a service or a receiver
        // starts from a notification. None without Firefox, or a label.
        private fun firefoxAction(context: Context, label: String?): Notification.Action? {
            if (label == null) return null
            val intent = context.packageManager
                .getLaunchIntentForPackage(BuildConfig.OWL_FIREFOX_PACKAGE)
                ?.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
                ?: return null
            val pending = PendingIntent.getActivity(
                context,
                REQUEST_FIREFOX,
                intent,
                PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
            )
            return Notification.Action.Builder(null, label, pending).build()
        }
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        // The notification's Close, before startForeground(): in a process
        // Android started for it alone (no Qt), the notification must not
        // come back while the process ends.
        if (intent?.action == CLOSE) {
            AppExit.close(this)
            return START_NOT_STICKY
        }
        val title = intent?.getStringExtra("title")
        val text = intent?.getStringExtra("text")
        val `when` = intent?.getLongExtra("when", 0) ?: 0
        val open = intent?.getStringExtra("open")
        val close = intent?.getStringExtra("close")
        try {
            startForeground(
                NOTIFICATION,
                build(this, title ?: "Image Board Helper", text ?: ADDRESS, `when`, open, close),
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

    // adb shell dumpsys activity service <package>/com.rocha.owlview.BridgeService
    override fun dump(fd: FileDescriptor?, writer: PrintWriter, args: Array<out String>?) {
        val line = agentLine
        if (line.isNotEmpty()) writer.println(line)
    }
}
