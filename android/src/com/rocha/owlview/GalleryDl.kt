// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.content.Context
import java.io.File
import java.util.concurrent.ConcurrentHashMap

// gallery-dl in a process of its own, one per download (the user's choice,
// 2026-11-25), on youtubedl-android's Python with the app's gallery-dl zip
// (assets/gallerydl.zip: gallery-dl and requests, pure Python) on its
// PYTHONPATH. The environment is youtubedl-android's own for yt-dlp (its
// YoutubeDL.kt), which unpacked that Python first (ytdlp::prepare()).
object GalleryDl {
    private const val ZIP_ASSET = "gallerydl.zip"
    private val processes = ConcurrentHashMap<String, Process>()
    // Cancelled before their process was there.
    private val stopped: MutableSet<String> = ConcurrentHashMap.newKeySet()

    // Runs gallery-dl with args as processId until it ends or cancel();
    // "<exit code>\n<stdout and stderr>".
    @JvmStatic
    fun run(context: Context, args: List<String>, processId: String): String {
        val zip = zipOf(context)
        val python = File(context.applicationInfo.nativeLibraryDir, "libpython.so")
        val home = File(context.noBackupFilesDir, BuildConfig.OWL_PYTHON_HOME)
        val builder = ProcessBuilder(listOf(python.absolutePath, "-m", "gallery_dl") + args)
        builder.redirectErrorStream(true)
        builder.environment().apply {
            this["LD_LIBRARY_PATH"] = home.absolutePath + BuildConfig.OWL_PREFIX_LIBRARIES
            this["SSL_CERT_FILE"] = home.absolutePath + BuildConfig.OWL_PREFIX_CA_BUNDLE
            this["PYTHONHOME"] = home.absolutePath
            this["HOME"] = home.absolutePath
            this["TMPDIR"] = context.cacheDir.absolutePath
            this["PYTHONPATH"] = zip.absolutePath
        }
        val process = builder.start()
        processes[processId] = process
        // A cancel() that came as it started.
        if (stopped.remove(processId)) process.destroyForcibly()
        val output = process.inputStream.bufferedReader().readText()
        val code = process.waitFor()
        processes.remove(processId)
        stopped.remove(processId)
        return "$code\n$output"
    }

    // Stops processId's run at once.
    @JvmStatic
    fun cancel(processId: String) {
        val process = processes.remove(processId)
        if (process != null) process.destroyForcibly() else stopped.add(processId)
    }

    // The asset copied once per install of the app (its lastUpdateTime), so
    // an update brings a new gallery-dl. Synchronized: two downloads at once
    // both found no zip, and one's deleteRecursively() took the folder from
    // under the other's .part (2026-12-15: ENOENT on <stamp>.zip.part, both
    // in the same millisecond, and gallery-dl didn't run for either).
    @Synchronized
    private fun zipOf(context: Context): File {
        val stamp = context.packageManager
            .getPackageInfo(context.packageName, 0).lastUpdateTime
        val folder = File(context.filesDir, "gallerydl")
        val zip = File(folder, "$stamp.zip")
        if (!zip.exists()) {
            folder.deleteRecursively()
            folder.mkdirs()
            val part = File(folder, "$stamp.zip.part")
            context.assets.open(ZIP_ASSET).use { input ->
                part.outputStream().use { input.copyTo(it) }
            }
            part.renameTo(zip)
        }
        return zip
    }
}
