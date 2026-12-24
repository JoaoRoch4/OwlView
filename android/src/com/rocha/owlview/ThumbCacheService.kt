// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.Notification
import android.app.NotificationManager
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.os.IBinder
import android.os.PowerManager

// Keeps the app alive, and every core at work, while it makes the thumbnail
// cache (src/media/thumbs/thumbcache.cpp calls the companion's @JvmStatic
// functions through JNI): as ReduceService, a foreground service of the type
// mediaProcessing whose notification shows the progress, holding a partial
// wake lock so it goes on with the screen off.
class ThumbCacheService : Service() {
    companion object {
        private const val CHANNEL = "thumbcache"
        private const val NOTIFICATION = 5

        // From the app on screen (a tap on its button): Android refuses to start
        // a foreground service from the background.
        @JvmStatic
        fun start(context: Context, title: String?, text: String?) {
            val intent = Intent(context, ThumbCacheService::class.java)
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
            context.stopService(Intent(context, ThumbCacheService::class.java))
        }

        private fun build(context: Context, title: String?, text: String?, percent: Int): Notification {
            val builder = Notification.Builder(context, Notices.channel(context, CHANNEL, "Thumbnail cache"))
                .setSmallIcon(android.R.drawable.ic_popup_sync)
                .setContentTitle(title)
                .setContentText(text)
                .setContentIntent(Notices.tap(context))
            return Notices.live(builder, percent).build()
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
                ?.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "owlview:thumbcache")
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
