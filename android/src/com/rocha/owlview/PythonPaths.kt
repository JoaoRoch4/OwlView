// SPDX-License-Identifier: BSD-3-Clause
package com.rocha.owlview

import android.content.Context

// The folders the app's two Pythons live in, for the C++ that opens them
// (pythonlaunch.cpp, by owl::async::process; the user, 2026-12-27: "a e b em
// owl::async::process").
object PythonPaths {
    // [nativeLibraryDir, noBackupFilesDir, cacheDir], absolute.
    @JvmStatic
    fun of(context: Context): Array<String> = arrayOf(
        context.applicationInfo.nativeLibraryDir,
        context.noBackupFilesDir.absolutePath,
        context.cacheDir.absolutePath,
    )
}
