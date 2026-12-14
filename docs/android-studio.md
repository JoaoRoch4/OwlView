# Android Studio on the PC

[Português](android-studio.pt-BR.md) · **English**

**Android Studio (the PC, 2026-11-10):** the root's `settings.gradle.kts` (+ `build.gradle.kts`, `gradle.properties`, a Gradle 9.9.0 wrapper) only `includeBuild`s the generated `build/build-no-op/android-build` (`qtAndroidBuild` in `gradle.properties`; `build/build-debug/…` with `qtPreset=pc-android-debug` for -O0 C++); run and debug its **debug variant only** (`com.rocha.owlview.debug`, `com.example.qtmediaplayer.debug` before OwlView 0.0.1; never the release package from Android Studio). Before launch: Gradle task `owlview:qtBuild` (`qtmobilemedia:qtBuild` until 2026-12-12: a run configuration saved before then names the old one; pick the task again) (`cmake --build --preset <qtPreset>`). Kotlin edits land in `android/src` (`android/build.gradle.kts` reads it as `../../android/src`); the manifest and `res` there are copies: edit `android/`'s. C++ isn't indexed (no `externalNativeBuild`): CLion or clangd.
