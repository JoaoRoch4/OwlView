---
name: gradle
description: "Use when touching OwlView's Gradle: android/build.gradle.kts, android/settings.gradle, android/gradle.properties, the wrappers (android/gradle/wrapper, gradle/wrapper), the root settings.gradle.kts/build.gradle.kts/gradle.properties (Android Studio), ~/.gradle/gradle.properties; when bumping AGP, Gradle, the Kotlin compiler, compileSdk, build-tools or a Maven dependency (androidx, youtubedl-android, Shizuku); when the APK step fails after androiddeployqt (Gradle errors, aapt2, \"Could not resolve\", dexing, Kotlin compile daemon, OutOfMemoryError, the daemon killed); when logs/gradle-*.log or logs/java-*.log need reading; when a BuildConfig field or a manifest placeholder is missing."
---

# OwlView's Gradle

**Gradle is the last step of a CMake build, never the build itself.** `cmake --build`
compiles the C++ and QML, then `androiddeployqt` copies `android/` over Qt's Gradle
template into `<build dir>/android-build/` and runs Gradle there (`assembleRelease`;
`assembleDebug` for the `.debug` and `.reldebug` APKs). Nobody runs `./gradlew` in
`android/`: that folder is a source, not a project. On the phone this is heavy work: it
goes through `native maestro …`, one build at a time (the home `CLAUDE.md`).

## The two Gradle projects

| | `android/` → `<build>/android-build/` | the repository's root |
|---|---|---|
| What | the APK's project, generated on every CMake build | Android Studio's entry point (the PC): a composite build that includes `build/build-no-op/android-build` |
| Build script | `android/build.gradle.kts` (Kotlin DSL); `android/settings.gradle` sets `rootProject.buildFileName = 'build.gradle.kts'`, since the template's Groovy `build.gradle` sits beside it | `build.gradle.kts` (the `qtBuild` task runs `cmake --build --preset <qtPreset>`), `settings.gradle.kts` |
| Wrapper | `android/gradle/wrapper/` (9.8.1, with `distributionSha256Sum`): the version the rule "Versões" means | `gradle/wrapper/` (9.9.0, `docs/android-studio.md`): Android Studio's only, not the one "Versões" names |
| Properties | `android/gradle.properties`, copied over the template's; androiddeployqt appends its keys (`buildDir`, `qtAndroidDir`, the SDK versions, `legacyPackaging`…) | `gradle.properties` (the daemon's memory for Android Studio, `qtAndroidBuild`, `qtPreset`) |

Edit `android/`, never `android-build/`: the next build copies over it. androiddeployqt
never deletes there, so `CMakeLists.txt` removes Kotlin files gone from `android/src`.
Android Studio: `docs/android-studio.md` (debug variant only).

## What feeds the build script

- **`qtmediaplayer.properties`**, which `CMakeLists.txt` writes into `android-build/`:
  `debugSuffix`, `debugLabel`, `debugRes`, and every one-line `OWL_*` macro of
  `src/core/addresses.h`, `serveraddresses.h`, `pathaddresses.h` and
  `webaddresses.h` (`cmake/addresses.cmake`). `build.gradle.kts` makes each a
  `BuildConfig` field and a manifest placeholder `${OWL_*}`; `applicationId` is
  `OWL_APP_ID`. Without them the build stops ("configure again with CMake").
- androiddeployqt's keys: `androidPackageName` (namespace), `androidCompileSdkVersion`,
  `androidBuildToolsVersion`, `androidNdkVersion`, `legacyPackaging`
  (`QT_ANDROID_LEGACY_PACKAGING TRUE`: youtubedl-android runs `libpython.so` as a
  process). The SDK numbers come from `CMakeLists.txt`'s `QT_ANDROID_*` properties.
- Dependencies (`dependencies {}`): `libs/` (Qt's jars/aars), androidx.core,
  youtubedl-android (its library alone: yt-dlp's ffmpeg is the player's, `ffmpeg-libs/`), the Kotlin BOM, Shizuku api + provider. Repos:
  `google()` and `mavenCentral()` only.

## The phone (native Termux)

- **JDK 25** (`openjdk-25`, `$PREFIX/lib/jvm/java-25-openjdk`) runs Gradle, the newest Termux has (the cloud runs 27); the APK's
  bytecode targets Java 17 (`sourceCompatibility`/`targetCompatibility`).
- **aapt2:** the Maven aapt2 is an x86_64 binary; `~/.gradle/gradle.properties` has
  `android.aapt2FromMavenOverride=$PREFIX/bin/aapt2` (setup-termux.py's `gradle` step),
  and that file wins over the project's.
- **Memory:** the template's `org.gradle.jvmargs=-Xmx3200m` on a phone with ~5.5 GB,
  plus Kotlin's compile daemon. When the low-memory killer fires, Termux, the container
  and every session go with it. `maestro step gradle-stop <preset>` stops a build's daemons,
  and the maestro stops Kotlin's idle compile daemons before and after a build.
- **R8** (`isMinifyEnabled`, 2026-12-23) runs for the release and the reldebug only, on
  `android/proguard-rules.pro`; it runs again only when Kotlin, Java or a library changed.
  After a new JNI call into a library: a `-keep` there, then `cmake/jni_check.py src <apk>`.
  Resources shrink with it (`isShrinkResources`): one asked for by its name goes into
  `android/res/raw/keep_owlview.xml`. AppCompat is excluded from every configuration.
- **Caches:** `org.gradle.caching=true` (the build cache gives back dexing and resource
  merging); **no configuration cache** (the Kotlin plugin's `compileReleaseKotlin`
  can't be stored, tried 2026-11-20).
- **Logs:** `logs/gradle-<preset>-<date>.log` (the APK step, Gradle at info) and
  `logs/java-<preset>-<date>.log` (the daemon during the build); the maestro's
  `gradle and java` step sums them up, `-v` shows everything. The APK step runs in
  Ninja's console pool (`CMakeLists.txt` redefines Qt's function) so it streams.

## Bumping a version

"Versões" in the root `CLAUDE.md` is the rule: the newest stable, the same number
everywhere it appears. For each:

| What | Where it goes |
|---|---|
| AGP | `classpath("com.android.tools.build:gradle:…")` in `android/build.gradle.kts` |
| Gradle | `android/gradle/wrapper/gradle-wrapper.properties` (URL **and** `distributionSha256Sum`) |
| Kotlin compiler | `kotlin-gradle-plugin` in `buildscript`, and the `kotlin-bom` in `dependencies {}` (the same version) |
| compileSdk, build-tools, target | `QT_ANDROID_COMPILE_SDK_VERSION` etc. in `CMakeLists.txt`, the Termux SDK (`sdkmanager`), `build-apk.yml` |
| JDK | Termux's `openjdk-*`, `build-apk.yml`'s `setup-java` |
| A Maven library | its line in `dependencies {}`; read its release notes for a compileSdk floor (androidx.core 1.19 wants 37) |

Then a native build (`native maestro B -B`) and the cloud's Build APK, which runs the
same Gradle on Linux (`.github/workflows/build-apk.yml`, Java 27 since 2026-12-23, `cache: gradle`). A
version bump that changes the APK bumps the patch in `VERSION` in the same commit.

## Common mistakes

| Symptom | Cause |
|---|---|
| A Kotlin edit didn't take | edited `android-build/src` instead of `android/src` |
| `BuildConfig.OWL_X` unresolved, `${OWL_X}` left in the manifest | the macro isn't a one-line `#define` in `addresses.h`, or no configure ran since |
| aapt2 "Syntax error" or exec format error on the phone | the aapt2 override is missing from `~/.gradle/gradle.properties` |
| The whole session dies during the APK step | the low-memory killer: one build at a time, nothing heavy beside it |
| Gradle picks the Groovy `build.gradle` | `android/settings.gradle` lost `rootProject.buildFileName` |
| `compileReleaseKotlin` fails to serialize | someone enabled the configuration cache |
