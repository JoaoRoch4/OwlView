// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.content.Context
import android.os.Process
import java.io.ByteArrayOutputStream

// What Android says of the app and the app can't ask by itself, for the debug
// bridge's GET /debug/system (src/connection/bridge/systemreports.cpp). Two
// ways to a shell that may ask: the phone's own ADB, once the app is paired
// with it (AdbShell.kt; the user, 2026-12-25: "Faz o app se conectar no ADB,
// porque o Shizuki não tá funcionando"), else Shizuku (ShizukuReports.kt).
object SystemReports {
    @Volatile
    private var closing = false

    // The connection of the report on its way; null while there is none.
    @Volatile
    private var link: AdbLink? = null

    // Why there is no report now, in words; "" when there can be. It asks
    // nobody that could keep it waiting.
    @JvmStatic
    fun missing(context: Context): String {
        val adb = AdbShell.missing(context)
        if (adb.isEmpty()) return ""
        val shizuku = ShizukuReports.missing()
        return if (shizuku.isEmpty()) "" else "$adb; or $shizuku"
    }

    // The report's text: ADB's, or Shizuku's when ADB can't. One at a time,
    // never on the main thread.
    @JvmStatic
    @Synchronized
    fun read(context: Context, name: String): ByteArray {
        val command = ShellReports.command(name, context.packageName, Process.myPid())
        if (closing || command == null) return ByteArray(0)
        var why = AdbShell.missing(context)
        val text = ByteArrayOutputStream()
        if (why.isEmpty()) {
            try {
                AdbShell.connect(context) { closing }.use {
                    link = it
                    // stop() may have come between the two.
                    if (!closing) it.run(AdbLink.quoted(command), text, ShellReports.MOST_BYTES)
                }
                return text.toByteArray()
            } catch (e: Exception) {
                why = e.message ?: e.toString()
            } finally {
                link = null
            }
        }
        // What came before ADB broke is worth more than Shizuku's beginning.
        if (closing || text.size() > 0) return text.toByteArray() + "\n(ADB stopped: $why)\n".toByteArray()
        if (ShizukuReports.missing().isEmpty()) return ShizukuReports.read(context, name)
        return "(ADB gave no report: $why)\n".toByteArray()
    }

    // The app is closing: the report on its way ends with what it has, and
    // none starts after it.
    @JvmStatic
    fun stop() {
        closing = true
        runCatching { link?.close() }
        ShizukuReports.stop()
    }
}
