// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.os.Binder
import android.os.Parcel
import android.os.ParcelFileDescriptor
import java.io.FileOutputStream
import java.io.IOException
import java.util.concurrent.TimeUnit
import kotlin.concurrent.thread
import kotlin.system.exitProcess

// Android's shell, for the debug bridge's reports (ShizukuReports.kt): it
// runs in a process that Shizuku starts as the shell's user, never in the
// app's, and nothing of Qt is there. It runs the commands below and no
// other, each of which only reads: whoever holds the bridge's token gets
// these reports, not a shell.
class ShellService : Binder() {
    companion object {
        const val DESCRIPTOR = "com.rocha.owlview.ShellService"

        // Its name, the app's package and process, and where to write.
        const val REPORT = FIRST_CALL_TRANSACTION

        // Shizuku's own, when the app lets go of the service.
        private const val DESTROY = 16777115

        // A command that hangs ends here, before the app stops waiting
        // (ShizukuReports.READ_S).
        private const val COMMAND_S = 15L

        private fun command(name: String, app: String, pid: Int): List<String>? = when (name) {
            // The system's lines that name the app: what it did to it.
            "logcat" -> listOf("logcat", "-d", "-v", "threadtime", "-e", app.replace(".", "\\."))
            "crashes" -> listOf("logcat", "-d", "-b", "crash", "-v", "threadtime", "-t", "2000")
            "exits" -> listOf("dumpsys", "activity", "exit-info", app)
            "memory" -> listOf("dumpsys", "meminfo", app)
            "frames" -> listOf("dumpsys", "gfxinfo", app)
            "threads" -> listOf("top", "-H", "-b", "-n", "1", "-p", pid.toString())
            "process" -> listOf("dumpsys", "activity", "processes", app)
            "heat" -> listOf("dumpsys", "thermalservice")
            else -> null
        }
    }

    override fun onTransact(code: Int, data: Parcel, reply: Parcel?, flags: Int): Boolean {
        when (code) {
            REPORT -> {
                data.enforceInterface(DESCRIPTOR)
                val name = data.readString() ?: ""
                val app = data.readString() ?: ""
                val pid = data.readInt()
                val out = ParcelFileDescriptor.CREATOR.createFromParcel(data)
                // Not here: Android hands a binder its one-way calls one at a
                // time, and DESTROY would wait for the report's end.
                thread { ParcelFileDescriptor.AutoCloseOutputStream(out).use { write(command(name, app, pid), it) } }
            }
            DESTROY -> exitProcess(0)
            else -> return super.onTransact(code, data, reply, flags)
        }
        return true
    }

    private fun write(command: List<String>?, out: FileOutputStream) {
        if (command == null) return
        try {
            val process = ProcessBuilder(command).redirectErrorStream(true).start()
            thread(isDaemon = true) {
                if (!process.waitFor(COMMAND_S, TimeUnit.SECONDS)) process.destroyForcibly()
            }
            try {
                process.inputStream.copyTo(out)
            } finally {
                process.destroy()
            }
        } catch (_: IOException) {
            // No such command, or the app stopped reading.
        }
    }
}
