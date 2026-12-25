// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.Activity
import android.app.Notification
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.RemoteInput
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.provider.Settings
import kotlin.concurrent.thread

// Pairing with Wireless debugging: a notification takes the code, since
// Android closes the screen that shows it as soon as another app comes up.
// Settings' Permissions, its ADB row, puts it there (AppAccess.kt).
class AdbPairReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        val typed = RemoteInput.getResultsFromIntent(intent)?.getCharSequence(CODE)?.toString().orEmpty()
        val code = typed.filter(Char::isDigit)
        if (code.length != CODE_DIGITS) {
            ask(context, context.getString(R.string.adb_pair_six_digits))
            return
        }
        // The answer's spinner stops with the next notification.
        show(context, context.getString(R.string.adb_pair_working), again = false)
        val pending = goAsync()
        thread(name = "adb-pair") {
            try {
                AdbShell.pair(context, code)
                show(context, context.getString(R.string.adb_pair_done), again = false)
            } catch (_: AdbPairing.WrongCode) {
                ask(context, context.getString(R.string.adb_pair_wrong))
            } catch (_: AdbShell.NoPairing) {
                ask(context, context.getString(R.string.adb_pair_closed))
            } catch (e: Exception) {
                ask(context, context.getString(R.string.adb_pair_failed, e.message ?: e.toString()))
            } finally {
                pending.finish()
            }
        }
    }

    companion object {
        private const val CHANNEL = "adb"
        private const val ID = 4301
        private const val CODE = "code"
        private const val CODE_DIGITS = 6

        /**
         * Android's Developer options, at Wireless debugging, and the
         * notification for the code when one is needed. While they are hidden
         * Android only says so and closes that screen (seen in the emulator,
         * 2026-12-25): the one that brings them out, and how, in their place.
         */
        fun start(activity: Activity) {
            if (Settings.Global.getInt(activity.contentResolver, Settings.Global.DEVELOPMENT_SETTINGS_ENABLED, 0) == 0) {
                show(activity, activity.getString(R.string.adb_pair_developer), again = false)
                activity.startActivity(Intent(Settings.ACTION_DEVICE_INFO_SETTINGS))
                return
            }
            if (AdbShell.needsCode(activity)) ask(activity, activity.getString(R.string.adb_pair_how))
            val row = "toggle_adb_wireless"
            val screen = Intent(Settings.ACTION_APPLICATION_DEVELOPMENT_SETTINGS)
                // Settings' own way of scrolling to a row and lighting it up.
                .putExtra(":settings:fragment_args_key", row)
                .putExtra(":settings:show_fragment_args", Bundle().apply { putString(":settings:fragment_args_key", row) })
            activity.startActivity(screen)
        }

        private fun ask(context: Context, text: String) = show(context, text, again = true)

        private fun show(context: Context, text: String, again: Boolean) {
            val channel = Notices.channel(
                context, CHANNEL, context.getString(R.string.adb_pair_title), NotificationManager.IMPORTANCE_HIGH)
            val notice = Notification.Builder(context, channel)
                .setSmallIcon(android.R.drawable.ic_secure)
                .setContentTitle(context.getString(R.string.adb_pair_title))
                .setContentText(text)
                .setStyle(Notification.BigTextStyle().bigText(text))
                .setContentIntent(Notices.tap(context))
                .setOnlyAlertOnce(true)
                .setAutoCancel(true)
            if (again) notice.addAction(answer(context))
            context.getSystemService(NotificationManager::class.java).notify(ID, notice.build())
        }

        private fun answer(context: Context): Notification.Action {
            // Mutable: Android puts what was typed into it. It names this
            // class, so it goes nowhere else.
            val back = PendingIntent.getBroadcast(
                context, 0, Intent(context, AdbPairReceiver::class.java),
                PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_MUTABLE)
            val field = RemoteInput.Builder(CODE).setLabel(context.getString(R.string.adb_pair_code)).build()
            return Notification.Action.Builder(null, context.getString(R.string.adb_pair_type), back)
                .addRemoteInput(field)
                .build()
        }
    }
}
