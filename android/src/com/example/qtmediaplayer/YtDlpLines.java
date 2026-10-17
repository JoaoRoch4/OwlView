// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer;

import kotlin.Unit;
import kotlin.jvm.functions.Function3;

// youtubedl-android's progress callback, a Kotlin lambda, for C++
// (src/ytdlp.cpp): it hands each line yt-dlp writes to the native onLine,
// with handle (the C++ side's line handler). Called on the library's thread
// that reads yt-dlp's output.
public class YtDlpLines implements Function3<Float, Long, String, Unit> {
    private final long handle;

    public YtDlpLines(long handle) {
        this.handle = handle;
    }

    @Override
    public Unit invoke(Float progress, Long etaSeconds, String line) {
        onLine(handle, line);
        return Unit.INSTANCE;
    }

    private static native void onLine(long handle, String line);
}
