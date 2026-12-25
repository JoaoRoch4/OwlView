// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

// The commands behind the debug bridge's reports (src/ts/debug.mts has their
// names), for whoever runs them: ADB's shell (SystemReports.kt) or Shizuku's
// (ShellService.kt). These and no other, and each only reads: whoever holds
// the bridge's token gets these reports, not a shell.
internal object ShellReports {
    /** A command that hangs ends here, in seconds. */
    const val COMMAND_S = 15L

    /** The most a report brings; what comes after it is left out. */
    const val MOST_BYTES = 4 * 1024 * 1024

    fun command(name: String, app: String, pid: Int): List<String>? = when (name) {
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
