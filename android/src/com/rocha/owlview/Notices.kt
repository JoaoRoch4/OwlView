// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Context
import android.os.Bundle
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

    // A job's progress as a live update (the user, 2026-12-23: "E mostrar
    // atualizações ao vivo em alertas"): Android 16 keeps it on top, on the
    // lock screen and, with the percent, in the status bar, when the user
    // allows it (AppAccess's liveUpdates); else it is the plain notification.
    // The extra is what setRequestPromotedOngoing() puts: that function came
    // only with Android 16's second release and would crash on the first.
    // A percent below 0 isn't known yet.
    fun live(builder: Notification.Builder, percent: Int): Notification.Builder = builder
        .setProgress(100, maxOf(percent, 0), percent < 0)
        .setOngoing(true)
        .setOnlyAlertOnce(true)
        .setShortCriticalText(if (percent >= 0) "$percent%" else null)
        .addExtras(Bundle().apply {
            putBoolean(Notification.EXTRA_REQUEST_PROMOTED_ONGOING, true)
        })

    // A tap on a notification: the app, as its icon opens it.
    fun tap(context: Context): PendingIntent? {
        app?.let { return it }
        val intent = context.packageManager.getLaunchIntentForPackage(context.packageName) ?: return null
        return PendingIntent.getActivity(context, 0, intent, PendingIntent.FLAG_IMMUTABLE).also { app = it }
    }
}
