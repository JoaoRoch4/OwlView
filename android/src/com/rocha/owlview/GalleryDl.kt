// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.content.Context
import java.io.File

// The app's gallery-dl zip (assets/gallerydl.zip: gallery-dl and requests,
// pure Python), for the PYTHONPATH of the gallery-dl the C++ opens
// (gallerydl.cpp, by owl::async::process; the user, 2026-12-27: "a e b em
// owl::async::process"), one per download (the user's choice, 2026-11-25).
object GalleryDl {
    private const val ZIP_ASSET = "gallerydl.zip"

    // The asset copied once per install of the app (its lastUpdateTime), so
    // an update brings a new gallery-dl; its absolute path. Synchronized: two
    // downloads at once both found no zip, and one's deleteRecursively() took
    // the folder from under the other's .part (2026-12-15: ENOENT on
    // <stamp>.zip.part, both in the same millisecond, and gallery-dl didn't
    // run for either).
    @JvmStatic
    @Synchronized
    fun zip(context: Context): String {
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
        return zip.absolutePath
    }
}
