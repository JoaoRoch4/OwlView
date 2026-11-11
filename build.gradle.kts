// Android Studio's root build: see settings.gradle.kts.

// Not build/: that is CMake's (the pc-android preset's).
layout.buildDirectory = file(".gradle/root-build")

// The C++ and the generated Gradle project, through CMake: Android Studio's
// run configuration runs it in "Before launch" (Run Gradle task
// qtmobilemedia:qtBuild), so libs/ holds the current C++ before Android Studio
// builds and installs the debug APK. It runs Gradle once itself
// (androiddeployqt's assembleDebug): expected. Needs the variables of
// ~/.config/environment.d/qtmediaplayer.conf, which the graphical session
// loads (Android Studio started from a terminal without them: source it first).
tasks.register<Exec>("qtBuild") {
    group = "qt"
    description = "cmake --build --preset <qtPreset> (the C++ and libs/)"
    val preset = providers.gradleProperty("qtPreset").getOrElse("pc-android")
    workingDir = rootDir
    commandLine("cmake", "--build", "--preset", preset)
}
