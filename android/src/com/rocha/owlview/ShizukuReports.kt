// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.content.ComponentName
import android.content.Context
import android.content.ServiceConnection
import android.content.pm.PackageManager
import android.os.IBinder
import android.os.Parcel
import android.os.ParcelFileDescriptor
import android.os.Process
import java.util.concurrent.CompletableFuture
import java.util.concurrent.TimeUnit
import rikka.shizuku.Shizuku

// What Android says of the app and the app can't ask by itself, for the
// debug bridge's GET /debug/system (src/connection/bridge/systemreports.cpp;
// the user, 2026-12-22: "complementa a ponte de debug pelo shisuku").
object ShizukuReports {
    private const val START_S = 10L

    // The most a report brings; what comes after it is left out.
    private const val MOST_BYTES = 4 * 1024 * 1024

    // Ends the report on its way; null while there is none.
    @Volatile
    private var end: (() -> Unit)? = null

    @Volatile
    private var closing = false

    // Why there is no report now, in words; "" when there can be.
    @JvmStatic
    fun missing(): String =
        try {
            when {
                !AppAccess.shizukuRuns() -> "Shizuku is not running: start it in its app"
                Shizuku.checkSelfPermission() != PackageManager.PERMISSION_GRANTED ->
                    "the app may not use Shizuku: allow it in Settings, Permissions"
                else -> ""
            }
        } catch (e: RuntimeException) {
            "Shizuku went away: $e"
        }

    // The report's text. It starts the shell's process and ends it after:
    // about a second, and up to ShellService.COMMAND_S more. One at a time,
    // never on the main thread, which brings the service here.
    @JvmStatic
    @Synchronized
    fun read(context: Context, name: String): ByteArray {
        val args = Shizuku.UserServiceArgs(ComponentName(context.packageName, ShellService::class.java.name))
            .daemon(false)
            .processNameSuffix("shell")
            .version(1)
        val service = CompletableFuture<IBinder>()
        val connection = object : ServiceConnection {
            override fun onServiceConnected(name: ComponentName?, binder: IBinder?) {
                binder?.let(service::complete)
            }

            override fun onServiceDisconnected(name: ComponentName?) = Unit
        }
        val letGo = { runCatching { Shizuku.unbindUserService(args, connection, true) } }
        end = {
            service.cancel(true)
            letGo()
        }
        return try {
            if (closing) return ByteArray(0)
            Shizuku.bindUserService(args, connection)
            ask(service.get(START_S, TimeUnit.SECONDS), context.packageName, name)
        } catch (e: Exception) {
            "(Shizuku gave no report: $e)\n".toByteArray()
        } finally {
            end = null
            letGo()
        }
    }

    // The app is closing: the report on its way ends with what it has, and
    // none starts after it. The shell's process goes, and the pipe with it.
    @JvmStatic
    fun stop() {
        closing = true
        end?.invoke()
    }

    private fun ask(shell: IBinder, app: String, name: String): ByteArray {
        val (from, to) = ParcelFileDescriptor.createPipe()
        return ParcelFileDescriptor.AutoCloseInputStream(from).use { text ->
            val data = Parcel.obtain()
            try {
                data.writeInterfaceToken(ShellService.DESCRIPTOR)
                data.writeString(name)
                data.writeString(app)
                data.writeInt(Process.myPid())
                to.writeToParcel(data, 0)
                // One way: the text is read here while the shell writes it, a
                // pipe holds only 64 KB.
                shell.transact(ShellService.REPORT, data, null, IBinder.FLAG_ONEWAY)
            } finally {
                data.recycle()
                // The shell has its own: the text ends when that one closes.
                to.close()
            }
            text.readNBytes(MOST_BYTES)
        }
    }
}
