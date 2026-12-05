plugins {
    id("org.gradle.toolchains.foojay-resolver-convention") version "1.0.0"
}
// Android Studio's entry point (the PC, 2026-11-10). The APK's Gradle project
// is the one androiddeployqt generates in <build dir>/android-build from
// android/ on every CMake build; this root only includes it (a composite
// build), so Android Studio syncs it, runs and debugs the app, and reads
// logcat. The real build stays CMake's: cmake --build --preset <qtPreset>
// (the qtBuild task of build.gradle.kts, the run configuration's "Before
// launch" step) refreshes the C++ libraries in libs/. Which build dir and
// preset: qtAndroidBuild and qtPreset in gradle.properties.
// Kotlin edits land in android/src (android/build.gradle.kts reads it from
// there); the manifest and res of the generated project are copies: edit
// android/'s.
// C++ isn't indexed here (Android Studio only does it through
// externalNativeBuild): CLion or clangd.

rootProject.name = "qtmobilemedia"

val qtAndroidBuild = providers.gradleProperty("qtAndroidBuild")
    .getOrElse("build/build-no-op/android-build")
// The app's build.gradle.kts (OwlView 0.0.1), which androiddeployqt copies
// from android/ over Qt's template: the template's Groovy build.gradle is
// there too, but only android/settings.gradle names the Kotlin one.
if (file("$qtAndroidBuild/build.gradle.kts").exists()) {
    includeBuild(qtAndroidBuild)
} else {
    logger.warn(
        "qtmobilemedia: no $qtAndroidBuild yet; configure and build its " +
            "preset first (cmake --preset <preset> && cmake --build " +
            "--preset <preset>), then sync again."
    )
}
