// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.os.Looper

// Android's main thread, seen from another one (src/android/app/mainthread.cpp):
// when it stops answering, where it is stuck.
object MainThread {
    // Its calls, enough of them to pass Android's own and reach the app's.
    private const val FRAMES = 24

    @JvmStatic
    fun where(): String =
        Looper.getMainLooper().thread.stackTrace.take(FRAMES).joinToString("\n")
}
