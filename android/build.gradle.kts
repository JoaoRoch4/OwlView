// OwlView: Qt 6.12's template (<Qt>/src/android/templates/build.gradle, AGP
// 9.2.1) in Kotlin (the user's request of 2026-11-28, "faz em kotlin"), with
// yt-dlp's library and its FFmpeg added. The versions are the latest stable
// ones (2026-10-17, the user's request): AGP 9.4.1, with Gradle 9.8.1 from
// gradle/wrapper next to this file, which overrides Qt's 9.5.1. Re-sync it
// when Qt is upgraded.
//
// androiddeployqt copies Qt's template (its build.gradle and settings.gradle)
// into <build>/android-build and then this folder over it, so the template's
// Groovy build.gradle stays beside this file: settings.gradle, next to it,
// names this one the build file (Gradle would take the Groovy one first).
// androiddeployqt reads the namespace and the compile SDK's form from the
// template's, which writes the same as this one wants.

buildscript {
    repositories {
        google()
        mavenCentral()
    }

    dependencies {
        //noinspection AndroidGradlePluginVersion
        classpath("com.android.tools.build:gradle:9.4.1")
        // The Kotlin compiler AGP's built-in Kotlin uses (2026-11-25, the
        // first .kt, GalleryDl.kt): AGP 9.4.1 brings 2.2.0, which can't read
        // the kotlin-stdlib 2.4 that kotlin-bom below pins (metadata 2.4, it
        // reads up to 2.3). The same version as the bom, the latest stable.
        classpath("org.jetbrains.kotlin:kotlin-gradle-plugin:2.4.21")
    }
}

repositories {
    google()
    mavenCentral()
}

// What androiddeployqt writes into gradle.properties (asked by name: Gradle
// 9.6 deprecates `by project`).
fun qtValue(name: String): String = project.property(name) as String

val androidPackageName = qtValue("androidPackageName")
val androidCompileSdkVersion = qtValue("androidCompileSdkVersion")
val androidBuildToolsVersion = qtValue("androidBuildToolsVersion")
val androidNdkVersion = qtValue("androidNdkVersion")
val qtAndroidDir = qtValue("qtAndroidDir")
val qtMinSdkVersion = qtValue("qtMinSdkVersion")
val qtTargetSdkVersion = qtValue("qtTargetSdkVersion")
val qtTargetAbiList = qtValue("qtTargetAbiList")
val legacyPackaging = qtValue("legacyPackaging")
val qtGradlePluginType = qtValue("qtGradlePluginType")

// As the template does: the plugin comes from buildscript's classpath, which
// a plugins {} block of this same file can't see. So the android {} block is
// configure<ApplicationExtension> and the configurations are named by string
// (a typed accessor exists only for a plugins {} plugin). Always the
// application for this app.
apply(plugin = qtGradlePluginType)

// OwlView: the app's id, and which debuggable APK this is (debug or
// reldebug), written by CMakeLists.txt.
val flavour =
    java.util.Properties().apply {
        val flavourFile = file("qtmediaplayer.properties")
        if (flavourFile.isFile) flavourFile.inputStream().use { load(it) }
    }

// OwlView: the app's addresses, the macros of src/core/addresses.h, which
// CMakeLists.txt writes into qtmediaplayer.properties by the macros' own
// names (cmake/addresses.cmake). Each is a BuildConfig field of that name,
// the Kotlin's (BuildConfig.OWL_ANDROID_MIN_SDK: a number is an int, the rest are
// Strings), and a manifest placeholder (${OWL_TERMUX_AUTHORITY}).
val addresses: Map<String, String> =
    flavour.stringPropertyNames().filter { it.startsWith("OWL_") }.sorted()
        .associateWith { flavour.getProperty(it) }
if (addresses.isEmpty()) {
    throw GradleException(
        "qtmediaplayer.properties holds no OWL_ address: configure again with CMake " +
            "(src/core/addresses.h, cmake/addresses.cmake)",
    )
}

// AppCompat only comes along with yt-dlp's library, which never calls it, and
// Qt draws the app's screens. With it go emoji2 and the two initializers
// Android ran for them at every start of the app.
configurations.configureEach {
    exclude(group = "androidx.appcompat")
}

dependencies {
    "implementation"(fileTree(mapOf("dir" to "libs", "include" to listOf("*.jar", "*.aar"))))
    // 1.19 wants compileSdk 37 (QT_ANDROID_COMPILE_SDK_VERSION in CMakeLists.txt).
    "implementation"("androidx.core:core:1.19.1")
    // yt-dlp with its own Python and QuickJS (LinkResolver): it runs
    // libpython.so as a process, so the native libraries must be extracted
    // (QT_ANDROID_LEGACY_PACKAGING in CMakeLists.txt).
    "implementation"("io.github.junkfood02.youtubedl-android:library:0.18.1")
    // It asks for kotlin-stdlib-jdk8 1.7, AndroidX for a newer kotlin-stdlib,
    // which since 1.8 holds the jdk8 classes: one version for all, the latest.
    "implementation"(platform("org.jetbrains.kotlin:kotlin-bom:2.4.21"))
    // Shizuku's API and the provider its binder comes through
    // (AndroidManifest.xml): the debug bridge's system reports.
    "implementation"("dev.rikka.shizuku:api:13.1.5")
    "implementation"("dev.rikka.shizuku:provider:13.1.5")
}

// The folders of a source set, in place of AGP's defaults (what Groovy's
// srcDirs = [...] did; setSrcDirs is deprecated for this set).
fun com.android.build.api.dsl.AndroidSourceDirectorySet.only(vararg dirs: String) {
    directories.clear()
    directories.addAll(dirs)
}

tasks.withType<JavaCompile>().configureEach {
    options.compilerArgs.add("-Xlint:all")
}

configure<com.android.build.api.dsl.ApplicationExtension> {
    // The classes keep their package, OWL_JAVA_PACKAGE (the namespace, R and
    // the JNI names the C++ registers); the app's id is applicationId below,
    // OWL_APP_ID.
    namespace = androidPackageName
    compileSdkVersion(androidCompileSdkVersion)
    buildToolsVersion = androidBuildToolsVersion
    ndkVersion = androidNdkVersion

    // The Java and Kotlin come from the repository's android/src when it is
    // there (every preset builds one folder below the root:
    // build/android-build -> ../../android/src), not from the copy
    // androiddeployqt makes in src/. The files are the same, so the APK is
    // too; but Android Studio, which opens this generated project through the
    // root's settings.gradle.kts, then edits the real sources and not a copy
    // the next clean would throw away. The manifest and res stay the
    // generated ones (androiddeployqt fills the manifest and adds libs.xml).
    val ownSrc = file("../../android/src")
    val javaSrc = if (ownSrc.isDirectory) ownSrc.path else "src"

    sourceSets {
        getByName("main") {
            manifest.srcFile("AndroidManifest.xml")
            java.only("$qtAndroidDir/src", javaSrc, "java")
            kotlin.only("$qtAndroidDir/src", javaSrc, "kotlin")
            aidl.only("$qtAndroidDir/src", javaSrc, "aidl")
            // ytdlp-res: yt-dlp from GitHub (cmake/ytdlp_zipapp.py). Not in
            // res/, where androiddeployqt deletes what android/res/ lacks.
            res.only("$qtAndroidDir/res", "res", "ytdlp-res")
            resources.only("resources")
            // gallery-dl from GitHub (cmake/gallerydl_zipapp.py).
            assets.only("assets", "gallerydl-assets")
            // ffmpeg-libs: the ffmpeg and ffprobe yt-dlp runs (the root's
            // CMakeLists.txt).
            jniLibs.only("libs", "ffmpeg-libs")
        }
        // The debuggable APKs' resources override main's by name (see
        // buildTypes): res-debug/ for .debug, res-reldbg/ for .reldebug, both
        // Gradle's debug build type, so CMake names the folder (debugRes).
        // Not AGP's default src/debug/res, which would sit inside the src/
        // androiddeployqt copies the Java into.
        getByName("debug") {
            res.only(flavour.getProperty("debugRes", "res-debug"))
            // The NDK's lldb-server (the root's CMakeLists.txt): in these two
            // and never in the release.
            jniLibs.only("lldb-libs")
        }
    }

    // No lint pass on every release build (lintVitalRelease and its analysis
    // ran each time, for nothing on a personal app).
    lint {
        checkReleaseBuilds = false
    }

    // Three apps, picked by the CMake preset (2026-10-25, the user's choice:
    // "dois apks diferentes escolhendo no build e com assinaturas
    // diferentes"; the third 2026-11-20): androiddeployqt runs
    // assembleRelease for a Release build and assembleDebug for a Debug or
    // RelWithDebInfo one.
    // - release: the app, com.rocha.owlview (since 0.0.1, 2026-11-28; until
    //   then com.example.qtmediaplayer, the legacy branch), not debuggable,
    //   signed by buildApk.py with the release key;
    // - debug: com.rocha.owlview.debug, "OwlView (debug)", debuggable (run-as
    //   reaches its files, a debugger or simpleperf attaches, Qt honours am
    //   start's applicationArguments and extraenvvars), signed with the debug
    //   key, its launcher icon all red (res-debug/);
    // - reldebug: the RelWithDebInfo build (preset android-relwithdebinfo,
    //   buildApk.py -X), com.rocha.owlview.reldebug, "OwlView (reldebug)",
    //   its icon green (res-reldbg/).
    // Each is a package of its own, so they install side by side with data of
    // their own. The labels go to the manifest's ${appLabel}:
    // QT_ANDROID_APP_NAME no longer names the app.
    buildTypes {
        // No R8 in any of them (the user, 2026-12-23: "Entao tira o r8"). It
        // can't see what a library makes by reflection, any more than what
        // the C++ calls by name: from 0.1.121 to 0.1.133 it left
        // commons-compress without the classes yt-dlp's Python is unzipped
        // with, and every download failed.
        getByName("release") {
            manifestPlaceholders["appLabel"] = "OwlView"
            // The server's tile (BridgeTile.kt), in this app alone.
            manifestPlaceholders["bridgeTile"] = "true"
        }
        getByName("debug") {
            applicationIdSuffix = flavour.getProperty("debugSuffix", ".debug")
            manifestPlaceholders["appLabel"] =
                flavour.getProperty("debugLabel", "OwlView (debug)")
            manifestPlaceholders["bridgeTile"] = "false"
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    androidResources {
        // Do not compress Qt binary resources file
        noCompress += "rcc"
        // The app's own languages (res/xml/locales_config.xml): the
        // libraries bring theirs in some eighty.
        localeFilters += listOf("en", "pt-rBR")
    }

    packaging {
        jniLibs {
            useLegacyPackaging = legacyPackaging.toBoolean()
            // youtubedl-android's lib*.zip.so are zip archives named as
            // libraries (Python's files, unpacked at run time),
            // not ELF: stripReleaseDebugSymbols ran llvm-strip on each and
            // failed eight times a build ("The file was not recognized as a
            // valid object file").
            keepDebugSymbols += "**/*.zip.so"
        }
        // What only Kotlin's reflection and debugger read, and the
        // libraries' version notes.
        resources.excludes += setOf(
            "DebugProbesKt.bin",
            "META-INF/*.version",
            "kotlin/**",
        )
    }

    // The addresses' BuildConfig fields (above).
    buildFeatures {
        buildConfig = true
    }

    defaultConfig {
        // The installed id, OWL_APP_ID of src/core/addresses.h since
        // 2026-12-03 (maestro reads it there too); before, a default here.
        applicationId = addresses["OWL_APP_ID"] ?: throw GradleException(
            "qtmediaplayer.properties has no OWL_APP_ID: configure again " +
                "with CMake (src/core/addresses.h)",
        )
        minSdk = qtMinSdkVersion.toInt()
        targetSdk = qtTargetSdkVersion.toInt()
        ndk.abiFilters += qtTargetAbiList.split(",")
        addresses.forEach { (name, value) ->
            if (value.isNotEmpty() && value.all(Char::isDigit)) {
                buildConfigField("int", name, value)
            } else {
                buildConfigField("String", name, "\"$value\"")
            }
            manifestPlaceholders[name] = value
        }
    }
}

// Native symbols (the user, 2026-12-11: "debug preserva, release estripa"):
// - release: AGP's stripReleaseDebugSymbols runs llvm-strip on every .so of
//   the APK (Qt's, FFmpeg's, the app's), on top of CMakeLists.txt's Release
//   link, which already stripped the app; only the youtubedl-android
//   *.zip.so above are kept, since they aren't ELF.
// - debug (.debug and .reldebug, both Gradle's debug type): every .so keeps
//   its symbols in the APK, so lldb, simpleperf and the tombstones see names
//   and lines; vcpkg's Debug libraries bring theirs at -O1
//   (triplets/arm64-android36.cmake).
configure<com.android.build.api.variant.ApplicationAndroidComponentsExtension> {
    onVariants(selector().withBuildType("debug")) { variant ->
        variant.packaging.jniLibs.keepDebugSymbols.add("**/*.so")
    }
}
