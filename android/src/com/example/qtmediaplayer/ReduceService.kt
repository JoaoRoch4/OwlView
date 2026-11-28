// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.os.IBinder
import android.os.PowerManager

// Keeps the app alive while a video is reduced to 1080p
// (src/reducemanager.cpp calls the companion's @JvmStatic functions, static
// methods of ReduceService, through JNI): a foreground service of the type
// Android 15 made for this, mediaProcessing (dataSync before), whose
// notification shows the progress, holding a partial wake lock so the
// conversion goes on with the screen off. Apart from DownloadService: its own
// channel and notification.
class ReduceService : Service() {
    companion object {
        private const val CHANNEL = "conversions"
        private const val NOTIFICATION = 2

        // From the app on screen (a tap on Reduce): Android refuses to start
        // a foreground service from the background.
        @JvmStatic
        fun start(context: Context, title: String?, text: String?) {
            val intent = Intent(context, ReduceService::class.java)
                .putExtra("title", title)
                .putExtra("text", text)
            context.startForegroundService(intent)
        }

        // Progress: the notification only, so it works from the background
        // too. percent < 0 shows an indeterminate bar.
        @JvmStatic
        fun update(context: Context, title: String?, text: String?, percent: Int) {
            context.getSystemService(NotificationManager::class.java)
                ?.notify(NOTIFICATION, build(context, title, text, percent))
        }

        @JvmStatic
        fun stop(context: Context) {
            context.stopService(Intent(context, ReduceService::class.java))
        }

        private fun build(context: Context, title: String?, text: String?, percent: Int): Notification {
            val manager = context.getSystemService(NotificationManager::class.java)
            if (manager != null && manager.getNotificationChannel(CHANNEL) == null) {
                manager.createNotificationChannel(
                    NotificationChannel(CHANNEL, "Conversions", NotificationManager.IMPORTANCE_LOW),
                )
            }
            val tap = context.packageManager.getLaunchIntentForPackage(context.packageName)?.let {
                PendingIntent.getActivity(context, 0, it, PendingIntent.FLAG_IMMUTABLE)
            }
            return Notification.Builder(context, CHANNEL)
                .setSmallIcon(android.R.drawable.ic_popup_sync)
                .setContentTitle(title)
                .setContentText(text)
                .setProgress(100, maxOf(percent, 0), percent < 0)
                .setContentIntent(tap)
                .setOngoing(true)
                .setOnlyAlertOnce(true)
                .build()
        }
    }

    private var wakeLock: PowerManager.WakeLock? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val title = intent?.getStringExtra("title") ?: ""
        val text = intent?.getStringExtra("text") ?: ""
        // minSdk 36: mediaProcessing (Android 15) is always there.
        startForeground(
            NOTIFICATION,
            build(this, title, text, -1),
            ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROCESSING,
        )
        if (wakeLock == null) {
            wakeLock = getSystemService(PowerManager::class.java)
                ?.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "qtmediaplayer:reduce")
                ?.apply { acquire() }
        }
        return START_NOT_STICKY
    }

    // Android 15 caps mediaProcessing (and dataSync) services at 6 hours a
    // day.
    override fun onTimeout(startId: Int, foregroundServiceType: Int) {
        stopSelf()
    }

    override fun onDestroy() {
        wakeLock?.let { if (it.isHeld) it.release() }
        wakeLock = null
        super.onDestroy()
    }

    override fun onBind(intent: Intent?): IBinder? = null
}
