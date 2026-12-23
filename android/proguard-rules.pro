# SPDX-License-Identifier: BSD-3-Clause
#
# R8's rules, for the release and the reldebug APKs (build.gradle.kts; the
# user, 2026-12-23: "Tenta o r8", "Faz só pra versaao release e reldbg"). R8
# drops what no Java or Kotlin reaches, and it can't see the C++: a class or
# a method called through JNI is only a text there, and one that is gone
# fails when it is called, not in the build. So whatever the C++ may name
# stays whole, and only the libraries under it shrink. cmake/jni_check.py
# looks for every name the C++ uses in the finished APK.

# The app's own: called from src/ by name, and from the manifest. Also
# ShellService, which Shizuku starts in a process of its own by its name.
-keep class com.rocha.owlview.** { *; }

# Qt's: its C++ registers natives on these classes and calls them by name.
-keep class org.qtproject.** { *; }

# yt-dlp's library: only what src/connection/web/ytdlp.cpp calls. A new call
# there needs its line here (the emulator's perf runs yt-dlp once and looks
# for a method that isn't there). The rest of the library reads the video's
# details with Jackson, half of all the Java in the APK, and nothing here
# asks for them.
-keep class com.yausername.youtubedl_android.YoutubeDL {
    com.yausername.youtubedl_android.YoutubeDL getInstance();
    void init(android.content.Context);
    com.yausername.youtubedl_android.YoutubeDLResponse execute(com.yausername.youtubedl_android.YoutubeDLRequest, java.lang.String, kotlin.jvm.functions.Function3);
    boolean destroyProcessById(java.lang.String);
}
-keep class com.yausername.youtubedl_android.YoutubeDLRequest {
    <init>(java.lang.String);
    com.yausername.youtubedl_android.YoutubeDLRequest addCommands(java.util.List);
}
-keep class com.yausername.youtubedl_android.YoutubeDLResponse {
    java.lang.String getOut();
}
-keep class com.yausername.ffmpeg.FFmpeg {
    com.yausername.ffmpeg.FFmpeg getInstance();
    void init(android.content.Context);
}

# YoutubeDL makes a JSON reader when its class loads. With nobody to read
# from it, R8 may leave it out, and Jackson with it.
-assumenosideeffects class com.fasterxml.jackson.databind.ObjectMapper {
    <init>();
}

# What YoutubeDL.execute takes for its lines, by its name in a signature.
-keep interface kotlin.jvm.functions.** { *; }

# The names stay as they are: a stack trace in logcat, or the one the
# watchdog takes of the main thread (MainThread.kt), can be read.
-dontobfuscate
-keepattributes SourceFile,LineNumberTable,Signature,InnerClasses,EnclosingMethod,*Annotation*
