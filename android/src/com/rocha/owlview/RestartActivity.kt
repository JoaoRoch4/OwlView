// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.Activity
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.os.Process

// Starts the app again in a new process (the user, 2026-12-23: a USB drive
// stayed closed with "All files access" given). Android gives the group that
// opens a USB drive only to a process that starts with the access, and going
// back to the recent apps doesn't end one that a service of the app keeps.
// Invisible, and in a process of its own (android:process in the manifest):
// it outlives the app's, ends what is left of it and starts PlayerActivity.
// AppExit.kt opens it once Qt saved all.
class RestartActivity : Activity() {
    companion object {
        // The process to end.
        private const val EXTRA_PID = "pid"

        // From the app's process, while it is on screen: Android lets no app
        // start an activity from the background.
        fun open(context: Context) {
            context.startActivity(
                Intent(context, RestartActivity::class.java)
                    .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
                    .putExtra(EXTRA_PID, Process.myPid()),
            )
        }
    }

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        // Never 0 or less: a signal to those reaches every process of the app,
        // this one too.
        val old = intent.getIntExtra(EXTRA_PID, 0)
        if (old > 0) Process.killProcess(old)
        startActivity(Intent.makeRestartActivityTask(ComponentName(this, PlayerActivity::class.java)))
        finish()
        Process.killProcess(Process.myPid())
    }
}
