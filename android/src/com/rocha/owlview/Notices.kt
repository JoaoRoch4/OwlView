// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Context

// What the services' notifications share, asked of Android once per process:
// at each update (a percent of a download, a pause) it was four calls to the
// system for the same answers.
object Notices {
    private val channels = mutableSetOf<String>()
    private var app: PendingIntent? = null

    // The channel id, made the first time; Android ignores one it has.
    @Synchronized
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
    @Synchronized
    fun tap(context: Context): PendingIntent? {
        app?.let { return it }
        val intent = context.packageManager.getLaunchIntentForPackage(context.packageName) ?: return null
        return PendingIntent.getActivity(context, 0, intent, PendingIntent.FLAG_IMMUTABLE).also { app = it }
    }
}
