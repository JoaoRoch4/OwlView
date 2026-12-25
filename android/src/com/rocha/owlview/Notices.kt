// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Context
import android.content.Intent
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

    // Each tap's intent, by the place it leads to; empty: the app as its icon
    // opens it.
    private val taps = ConcurrentHashMap<String, PendingIntent>()

    // The channel id, made the first time; Android ignores one it has.
    fun channel(
        context: Context,
        id: String,
        name: String,
        importance: Int = NotificationManager.IMPORTANCE_LOW,
    ): String {
        if (id !in channels) {
            context.getSystemService(NotificationManager::class.java)?.let {
                it.createNotificationChannel(NotificationChannel(id, name, importance))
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

    // A tap on a notification, or on its live update's bubble: the app, as its
    // icon opens it, or at a place of it (PlayerActivity.NOTICE_PLACES; the
    // user, 2026-12-24: "quando tá fazendo download, vai para a página
    // download, porque ele só abre o aplicativo").
    fun tap(context: Context, place: String = ""): PendingIntent? {
        taps[place]?.let { return it }
        val intent = if (place.isEmpty()) {
            context.packageManager.getLaunchIntentForPackage(context.packageName) ?: return null
        } else {
            Intent(Intent.ACTION_MAIN)
                .setClass(context, PlayerActivity::class.java)
                .putExtra(PlayerActivity.EXTRA_PLACE, place)
        }
        // A request code each: two intents that differ in an extra alone are
        // the same one to Android, and the last would be every notification's.
        val code = if (place.isEmpty()) 0 else 1 + PlayerActivity.NOTICE_PLACES.indexOf(place)
        return PendingIntent.getActivity(context, code, intent, PendingIntent.FLAG_IMMUTABLE)
            .also { taps[place] = it }
    }
}
