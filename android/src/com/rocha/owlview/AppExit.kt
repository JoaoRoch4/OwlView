// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.ActivityManager
import android.content.Context
import android.content.Intent
import android.os.Process
import android.util.Log

// Closing the whole app (the user, 2026-12-07: "encerra o processo do app,
// limpa a memória e fecha o server"), from Android's side: the Image Board
// Helper server's notification has a Close (BridgeService.kt). close() asks
// Qt to quit (src/android/app/appexit.cpp's closeApp()): main()'s objects go
// as always, the lists saved and the server closed, and at the very end
// appexit.cpp calls endProcess(), which ends the process and frees all it
// held.
object AppExit {
    private const val TAG = "AppExit"

    // How long Qt gets to save the lists before the process goes all the
    // same: a save stuck for good must not keep the app alive.
    private const val GRACE_MS = 10_000L

    // How long RestartActivity gets to end this process before it ends
    // itself.
    private const val RESTART_MS = 5_000L

    // Registered by src/android/app/appexit.cpp: posts closeApp() to Qt's
    // thread.
    @JvmStatic
    private external fun quitApp()

    // From any thread.
    @JvmStatic
    fun close(context: Context) {
        val app = context.applicationContext
        try {
            quitApp()
        } catch (_: UnsatisfiedLinkError) {
            // A process Android started for a service alone: no Qt, so
            // nothing to save.
            endProcess(app)
            return
        }
        Thread({
            Thread.sleep(GRACE_MS)
            Log.w(TAG, "Qt didn't quit in ${GRACE_MS / 1000} s: ending the process")
            endProcess(app)
        }, "AppExit").apply { isDaemon = true }.start()
    }

    // The end (appexit.cpp, once Qt saved all): the foreground services
    // stopped first, or Android would start a sticky one again; the task out
    // of the recent apps; then the process killed, which frees its memory.
    // On Qt's thread, or on close()'s own.
    @JvmStatic
    fun endProcess(context: Context) {
        stopServices(context)
        context.getSystemService(ActivityManager::class.java)?.appTasks?.forEach {
            it.finishAndRemoveTask()
        }
        Process.killProcess(Process.myPid())
    }

    // The same end, and the app again in a new process (RestartActivity.kt),
    // which ends this one. The task stays until then: Android opens an
    // activity only for an app on screen.
    @JvmStatic
    fun restartProcess(context: Context) {
        stopServices(context)
        try {
            RestartActivity.open(context)
            Thread.sleep(RESTART_MS)
            Log.w(TAG, "RestartActivity didn't end the process")
        } catch (e: RuntimeException) {
            Log.w(TAG, "The app can't start again by itself", e)
        }
        endProcess(context)
    }

    private fun stopServices(context: Context) {
        for (service in listOf(
            BridgeService::class.java,
            PlaybackService::class.java,
            DownloadService::class.java,
            ReduceService::class.java,
        )) {
            context.stopService(Intent(context, service))
        }
    }
}
