// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Context
import java.util.concurrent.ConcurrentHashMap

// What the services' notifications share, asked of Android once per process:
// at each update (a percent of a download, a pause) it was four calls to the
// system for the same answers.
object Notices {
    // No lock around a call to Android: the services' own thread and
    // Android's main one come here, and neither waits for the other's. Two at
    // once only ask twice for the same thing.
    private val channels: MutableSet<String> = ConcurrentHashMap.newKeySet()

    @Volatile
    private var app: PendingIntent? = null

    // The channel id, made the first time; Android ignores one it has.
    fun channel(context: Context, id: String, name: String): String {
        if (id !in channels) {
            context.getSystemService(NotificationManager::class.java)?.let {
                it.createNotificationChannel(NotificationChannel(id, name, NotificationManager.IMPORTANCE_LOW))
                channels += id
            }
        }
        return id
    }

    // A tap on a notification: the app, as its icon opens it.
    fun tap(context: Context): PendingIntent? {
        app?.let { return it }
        val intent = context.packageManager.getLaunchIntentForPackage(context.packageName) ?: return null
        return PendingIntent.getActivity(context, 0, intent, PendingIntent.FLAG_IMMUTABLE).also { app = it }
    }
}
