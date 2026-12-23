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

# yt-dlp's library: the C++ calls YoutubeDL, YoutubeDLRequest and
# YoutubeDLResponse, and Jackson fills the mapper's classes by reflection.
-keep class com.yausername.** { *; }

# What YoutubeDL.execute takes for its lines, by its name in a signature.
-keep interface kotlin.jvm.functions.** { *; }

# The names stay as they are: a stack trace in logcat, or the one the
# watchdog takes of the main thread (MainThread.kt), can be read.
-dontobfuscate
-keepattributes SourceFile,LineNumberTable,Signature,InnerClasses,EnclosingMethod,*Annotation*
