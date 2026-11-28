// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer

// youtubedl-android's progress callback, a Kotlin lambda, for C++
// (src/ytdlp.cpp): it hands each line yt-dlp writes to the native onLine,
// with handle (the C++ side's line handler). Called on the library's thread
// that reads yt-dlp's output. The C++ makes it with the (J)V constructor and
// registers onLine on this class (the companion's @JvmStatic external is a
// static native method of YtDlpLines itself). The parameters are nullable,
// so a null from the library never throws before the line reaches C++.
class YtDlpLines(private val handle: Long) : (Float?, Long?, String?) -> Unit {
    override fun invoke(progress: Float?, etaSeconds: Long?, line: String?) {
        onLine(handle, line)
    }

    private companion object {
        @JvmStatic
        external fun onLine(handle: Long, line: String?)
    }
}
