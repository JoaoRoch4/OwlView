// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.content.Context
import android.media.MediaScannerConnection
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

// Has Android read a file into its media index (src/storage/fileactions.cpp):
// its trash takes only what is there, and a file that came by adb, by a PC or
// by an app writing past the index isn't until it is asked for.
object MediaScan {
    private const val WAIT_SECONDS = 10L

    // Waits for Android's answer: never on Android's main thread, which it
    // comes on. Whether the file is in the index now.
    @JvmStatic
    fun index(context: Context, path: String): Boolean {
        val done = CountDownLatch(1)
        var found = false
        MediaScannerConnection.scanFile(context, arrayOf(path), null) { _, uri ->
            found = uri != null
            done.countDown()
        }
        return done.await(WAIT_SECONDS, TimeUnit.SECONDS) && found
    }
}
