// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.Notification
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.ActivityNotFoundException
import android.content.ClipData
import android.content.ClipDescription
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.content.pm.ServiceInfo
import android.net.Uri
import android.os.IBinder
import android.os.PersistableBundle
import android.util.Log
import java.io.FileDescriptor
import java.io.PrintWriter

// Keeps Image Board Helper's server answering while the app is in the
// background (src/bridgeserver.cpp calls the companion's @JvmStatic
// functions, static methods of BridgeService, through JNI): a foreground
// service of type specialUse with an ongoing notification, so Android doesn't
// kill the app (lmkd takes cached apps first) while the user is in Firefox
// and the userscript calls the server. On while the settings switch the
// server on. The notification says what the last request did and when
// (update()), and the address while the script hasn't come with it. A tap opens
// the app. Three actions, the most Android shows: a copy of the address (the
// user, 2026-12-25: "coloque um botão que seja copiar o endereço de IP"; none
// opens the script any more: "Esquece o botão de abrir"), the server's switch,
// and Close, which ends the whole app (AppExit.kt). No wake lock:
// the server only waits, and DownloadService and ReduceService hold their own
// while they work.
class BridgeService : Service() {
    companion object {
        private const val TAG = "BridgeService"
        private const val CHANNEL = "bridge"
        private const val NOTIFICATION = 4

        // The actions' intents, back to this service, and what COPY copies.
        private const val COPY = "copy"
        private const val CLOSE = "close"
        private const val OFF = "off"
        private const val EXTRA_ADDRESS = "address"

        // Each action's PendingIntent has a request code of its own, or the
        // second would replace the first.
        private const val REQUEST_COPY = 1
        private const val REQUEST_CLOSE = 2
        private const val REQUEST_OFF = 3

        // In the foreground with its notification. The main thread says when
        // it is and when it is gone, stop() when it is about to be; start()
        // and update() read it on the app's.
        @Volatile
        private var shown = false

        // For the tile's (BridgeTile.kt) opening of the app, which goes back
        // once this runs.
        val running: Boolean get() = shown

        // The notification start() made, for onStartCommand(), which runs on
        // the main thread: made there, it asked Android four things in the
        // middle of the app's return, 27 ms of it (the perf of 2026-12-23).
        @Volatile
        private var made: Notification? = null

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
        // service from the background. Running already, it isn't started
        // again, which the main thread would have to answer at each return to
        // the app: its notification alone is renewed. when: the last contact,
        // in ms since the epoch (0 for none). copy, close and off: the actions'
        // labels, in the app's language (the C++'s tr()); address is what copy
        // copies, and none without one. False when it refused all the same.
        @JvmStatic
        fun start(
            context: Context,
            title: String?,
            text: String?,
            `when`: Long,
            copy: String?,
            address: String?,
            close: String?,
            off: String?,
        ): Boolean {
            val app = context.applicationContext
            val notification = build(app, title, text, `when`, copy, address, close, off)
            if (renew(app, notification)) return true
            made = notification
            return try {
                app.startForegroundService(Intent(app, BridgeService::class.java))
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
        // id, so it replaces the old one. Nothing once the service is gone,
        // and one that went meanwhile takes this notification with it. The
        // calls to Android are the caller's to wait for (an Errand's thread,
        // bridgeserver.cpp), not the main thread's, as they were until
        // 0.1.120.
        @JvmStatic
        fun update(
            context: Context,
            title: String?,
            text: String?,
            `when`: Long,
            copy: String?,
            address: String?,
            close: String?,
            off: String?,
        ) {
            if (!shown) return
            val app = context.applicationContext
            renew(app, build(app, title, text, `when`, copy, address, close, off))
        }

        // The notification in place of the running service's; false when there
        // is none, or it went meanwhile.
        private fun renew(app: Context, notification: Notification): Boolean {
            if (!shown) return false
            val notifications = app.getSystemService(NotificationManager::class.java) ?: return false
            notifications.notify(NOTIFICATION, notification)
            if (shown) return true
            notifications.cancel(NOTIFICATION)
            return false
        }

        // Not shown any more from here on, before Android gets to
        // onDestroy(): a start() right after has to start it again.
        @JvmStatic
        fun stop(context: Context) {
            shown = false
            context.stopService(Intent(context, BridgeService::class.java))
        }

        // The server's own page (bridgeserver.cpp's connectScript()), in
        // Firefox, where the userscript is; in the phone's browser without
        // it.
        @JvmStatic
        fun openPage(context: Context, page: String) {
            val view = Intent(Intent.ACTION_VIEW, Uri.parse(page))
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            try {
                context.startActivity(Intent(view).setPackage(BuildConfig.OWL_FIREFOX_PACKAGE))
            } catch (_: ActivityNotFoundException) {
                try {
                    context.startActivity(view)
                } catch (e: ActivityNotFoundException) {
                    Log.w(TAG, "no browser: $e")
                }
            }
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
            copy: String?,
            address: String?,
            close: String?,
            off: String?,
        ): Notification {
            val builder = Notification.Builder(context, Notices.channel(context, CHANNEL, "Image Board Helper server"))
                .setSmallIcon(android.R.drawable.stat_sys_download_done)
                .setContentTitle(title)
                .setContentText(text)
                // The whole text when pulled down: the token at the end
                // doesn't fit in one line.
                .setStyle(Notification.BigTextStyle().bigText(text))
                .setContentIntent(Notices.tap(context))
                .setCategory(Notification.CATEGORY_SERVICE)
                .setOngoing(true)
                .setOnlyAlertOnce(true)
            // The last contact, which Android shows as "2 min"; none before one.
            if (`when` > 0) {
                builder.setWhen(`when`).setShowWhen(true)
            } else {
                builder.setShowWhen(false)
            }
            if (!address.isNullOrEmpty()) {
                builder.addAction(ownAction(context, copy, COPY, REQUEST_COPY, address))
            }
            // The switch of the settings, from here (the user's AutorTodo:
            // "botão de desligar o servidor"); empty with the server off,
            // when only the debug bridge answers.
            if (!off.isNullOrEmpty()) {
                builder.addAction(ownAction(context, off, OFF, REQUEST_OFF))
            }
            if (close != null) {
                builder.addAction(ownAction(context, close, CLOSE, REQUEST_CLOSE))
            }
            return builder.build()
        }

        // Back to this service (onStartCommand()), which is running while its
        // notification shows.
        private fun ownAction(
            context: Context,
            label: String?,
            action: String,
            request: Int,
            address: String? = null,
        ): Notification.Action {
            val pending = PendingIntent.getService(
                context,
                request,
                Intent(context, BridgeService::class.java).setAction(action).putExtra(EXTRA_ADDRESS, address),
                PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
            )
            return Notification.Action.Builder(null, label, pending).build()
        }

        // Android shows what was copied by itself; marked as a password, which
        // the address also is, it shows dots.
        private fun copyAddress(context: Context, address: String) {
            val clip = ClipData.newPlainText("Image Board Helper", address)
            clip.description.extras = PersistableBundle().apply {
                putBoolean(ClipDescription.EXTRA_IS_SENSITIVE, true)
            }
            context.getSystemService(ClipboardManager::class.java)?.setPrimaryClip(clip)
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
        if (intent?.action == COPY) {
            intent.getStringExtra(EXTRA_ADDRESS)?.let { copyAddress(this, it) }
            // In a process Android started for it alone there is no server.
            if (!shown) stopSelf()
            return START_NOT_STICKY
        }
        // The C++ switches the setting off, and that stops this service. In a
        // process with no Qt there is no server to stop.
        if (intent?.action == OFF) {
            if (!BridgeTile.switchOff()) stopSelf()
            return START_NOT_STICKY
        }
        try {
            startForeground(
                NOTIFICATION,
                made ?: build(this, "Image Board Helper", "", 0, null, null, null, null),
                ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE,
            )
            shown = true
            BridgeTile.serviceRuns()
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
