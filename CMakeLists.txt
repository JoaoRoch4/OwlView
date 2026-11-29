cmake_minimum_required(VERSION 3.16)

project(MediaPlayer LANGUAGES CXX)

# The app's version, from VERSION (cmake/appversion.cmake): not project()'s
# VERSION, which qt_add_qml_module would take for its modules' versions.
include(cmake/appversion.cmake)

# C++23, the user's standard for their projects (unset, clang used gnu++17).
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# A compile database in every build dir: clangd reads build/'s, and the ast
# target below reads the one of its own dir.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

# The linker: lld, the NDK's (back from mold the same day, 2026-11-23, the
# user's choice: "então volta pro lld", once mold turned out to keep no
# cache, while lld's ThinLTO cache makes the -x relinks incremental).
# -DMEDIAPLAYER_LINKER=mold still links the builds without ThinLTO with mold
# (the *-max presets can't: mold does LTO only through LLVMgold.so, which
# neither Termux's LLVM nor the NDK ship). An Android .so from mold 3.0 has
# what lld's has (Android's packed RELR relocations, BIND_NOW, 16 KB pages).
# Without ld.mold on PATH (pkg/apt install mold) it stays on lld and says so.
# CMake's own CMAKE_LINKER_TYPE has no MOLD for Clang on Android, hence
# -fuse-ld. Before every target, which take link options when made.
set(MEDIAPLAYER_LINKER "lld" CACHE STRING "The linker: lld or mold (ThinLTO builds always lld)")
set_property(CACHE MEDIAPLAYER_LINKER PROPERTY STRINGS lld mold)
if(MEDIAPLAYER_LINKER STREQUAL "mold" AND NOT CMAKE_INTERPROCEDURAL_OPTIMIZATION)
    find_program(MEDIAPLAYER_MOLD ld.mold NO_CMAKE_FIND_ROOT_PATH)
    if(MEDIAPLAYER_MOLD)
        add_link_options(-fuse-ld=mold)
        message(STATUS "Linker: mold (${MEDIAPLAYER_MOLD})")
    else()
        message(WARNING "MEDIAPLAYER_LINKER is mold, but there is no ld.mold "
            "on PATH: linking with lld")
    endif()
endif()

# Network: Image Board Helper's server (ScriptBridge, a QTcpServer).
# LinguistTools: lrelease, for the translations (i18n/); a cross build finds
# it in the host Qt (QT_HOST_PATH).
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Quick QuickControls2 Svg Multimedia
    Network LinguistTools)
# The APK's step (androiddeployqt, then Gradle) in Ninja's console pool, so its
# output shows as it comes: Ninja holds a step's output until it ends, and
# after "Copying MediaPlayerApp binary to apk folder" nothing showed for the
# minute Gradle ran (the user's request of 2026-11-20). Qt's own function
# gives USES_TERMINAL only with QT_ENABLE_VERBOSE_DEPLOYMENT, which also
# makes androiddeployqt verbose; this one, defined after Qt's, wins.
if(ANDROID)
    function(_qt_internal_android_get_use_terminal_for_deployment out_var)
        set(${out_var} USES_TERMINAL PARENT_SCOPE)
    endfunction()
endif()
# From vcpkg.json, built by Termux's vcpkg for arm64-android36 (the preset).
find_package(fmt CONFIG REQUIRED)
# Reads yt-dlp's JSON into a struct (LinkResolver).
find_package(reflectcpp CONFIG REQUIRED)
# Downloads and decodes links' thumbnails (imagefetch): libcurl over mbedTLS,
# libwebp for YouTube's WebP.
find_package(CURL CONFIG REQUIRED)
find_package(WebP CONFIG REQUIRED)
# The app's database (MediaDb, media.db): the files' facts for the drawer's
# sort, room for the posts' tags. vcpkg's, static: a bare -lsqlite would
# link the phone's private copy.
find_package(unofficial-sqlite3 CONFIG REQUIRED)
# AVIF pictures (Qt Image Formats has none): libavif with dav1d, in a static
# image format plugin of the app's own (qavif below).
find_package(libavif CONFIG REQUIRED)
# JPEG XL (libjxl, through pkg-config: it ships no CMake package) and
# cameras' RAW photos (LibRaw), in plugins of the app's own as AVIF
# (qjxl and qraw below; 2026-10-20).
find_package(PkgConfig REQUIRED)
pkg_check_modules(JXL REQUIRED libjxl libjxl_threads)
find_package(libraw CONFIG REQUIRED)
# The image boards' posts: their tags inside MP4 and Matroska (TagFile).
find_package(taglib CONFIG REQUIRED)
# ... and inside JPEG, PNG, WebP and TIFF as XMP (Exiv2, GPL-2.0-or-later).
find_package(exiv2 CONFIG REQUIRED)

qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(MediaPlayerApp
    src/main.cpp
    src/devoptions.h
    src/devoptions.cpp
    src/bridgeserver.h
    src/bridgeserver.cpp
    src/downloadmanager.h
    src/downloadmanager.cpp
    src/clipboard.h
    src/clipboard.cpp
    src/enumor.h
    src/documents.h
    src/documents.cpp
    src/fileactions.h
    src/fileactions.cpp
    src/filebrowser.h
    src/filebrowser.cpp
    src/framegrabber.h
    src/framegrabber.cpp
    src/haptics.h
    src/haptics.cpp
    src/keyboard.h
    src/keyboard.cpp
    src/curlcerts.h
    src/curlcerts.cpp
    src/folderpicker.h
    src/folderpicker.cpp
    src/filefetch.h
    src/filefetch.cpp
    src/imagefetch.h
    src/imagefetch.cpp
    src/jnicall.h
    src/justify.h
    src/justify.cpp
    src/systemgestures.h
    src/systemgestures.cpp
    src/hittest.h
    src/hittest.cpp
    src/colors.h
    src/colors.cpp
    src/draw.h
    src/draw.cpp
    src/drawwindows.h
    src/drawwindows.cpp
    src/drawtext.h
    src/drawtext.cpp
    src/textvalues.h
    src/lamp.h
    src/lamp.cpp
    src/render.h
    src/render.cpp
    src/staticvalues.h
    src/tabs.h
    src/tabs.cpp
    src/animations.h
    src/animations.cpp
    src/linkresolver.h
    src/linkresolver.cpp
    src/mediaindex.h
    src/mediaindex.cpp
    src/homefeed.h
    src/homefeed.cpp
    src/homeitems.h
    src/homestream.h
    src/homestream.cpp
    src/masonrylayout.h
    src/masonrylayout.cpp
    src/naturalorder.h
    src/naturalorder.cpp
    src/posttags.h
    src/posttags.cpp
    src/tagfile.h
    src/tagfile.cpp
    src/gifxmp.h
    src/gifxmp.cpp
    src/gallerydl.h
    src/gallerydl.cpp
    src/boardlogins.h
    src/boardlogins.cpp
    src/postimport.h
    src/postimport.cpp
    src/preferences.h
    src/preferences.cpp
    src/applocale.h
    src/applocale.cpp
    src/apptranslator.h
    src/apptranslator.cpp
    src/imageinfo.h
    src/imageinfo.cpp
    src/inforows.h
    src/historylist.h
    src/historylist.cpp
    src/foldermedia.h
    src/foldermedia.cpp
    src/mediaentry.h
    src/mediaentry.cpp
    src/medialist.h
    src/medialists.h
    src/medialists.cpp
    src/medialist.cpp
    src/m3ufile.h
    src/m3ufile.cpp
    src/mediainfo.h
    src/mediainfo.cpp
    src/info.h
    src/info.cpp
    src/fileinfo.h
    src/fileinfo.cpp
    src/mediakind.h
    src/mediakind.cpp
    src/medianotification.h
    src/medianotification.cpp
    src/memorycare.h
    src/memorycare.cpp
    src/onlinelist.h
    src/onlinelist.cpp
    src/openwith.h
    src/openwith.cpp
    src/playersession.h
    src/playersession.cpp
    src/playlistmodel.h
    src/playlistmodel.cpp
    src/playqueue.h
    src/playqueue.cpp
    src/playlistdata.h
    src/playlistlibrary.h
    src/playlistlibrary.cpp
    src/positionbook.h
    src/positionbook.cpp
    src/playlistsearch.h
    src/playlistsearch.cpp
    src/entryorder.h
    src/entryorder.cpp
    src/mediadb.h
    src/mediadb.cpp
    src/notifications.h
    src/notifications.cpp
    src/reducemanager.h
    src/reducemanager.cpp
    src/snapshotqueue.h
    src/snapshotqueue.cpp
    src/scenepreview.h
    src/seendata.h
    src/seedlists.h
    src/seedlists.cpp
    src/scenepreview.cpp
    src/scriptbridge.h
    src/scriptbridge.cpp
    src/debugbridge.h
    src/debugbridge.cpp
    src/seekpreview.h
    src/seekpreview.cpp
    src/statefile.h
    src/statefile.cpp
    src/thumbnailer.h
    src/thumbnailer.cpp
    src/thumbservice.h
    src/thumbservice.cpp
    src/thumbpages.h
    src/thumbpages.cpp
    src/threadpriority.h
    src/timetext.h
    src/timetext.cpp
    src/tilelayout.h
    src/tilelayout.cpp
    src/viewtops.h
    src/viewtops.cpp
    src/ytdlp.h
    src/ytdlp.cpp
    src/ytdlpattempts.h
    src/ytdlpattempts.cpp
    src/treepath.h
    src/treepath.cpp
    src/linkname.h
    src/linkname.cpp
    src/linkprompt.h
    src/linkprompt.cpp
    src/linkkinds.h
    src/linkkinds.cpp
    src/appaccess.h
    src/appaccess.cpp
    src/backstack.h
    src/backstack.cpp
    src/framepacing.h
    src/framepacing.cpp
    src/videoaspect.h
    src/videoaspect.cpp
    src/immersive.h
    src/immersive.cpp
    src/logfile.h
    src/logfile.cpp
    src/appversion.h
    src/appversion.cpp
    src/appbase.h
    src/qtobj.h
    src/qtobj.cpp
    src/screenrate.h
    src/screenrate.cpp
    src/framehint.h
    src/framehint.cpp
    src/previewrub.h
    src/previewrub.cpp
    src/devicelist.h
    src/devicelist.cpp
)
# The generated QML type registrations include the headers by name.
target_include_directories(MediaPlayerApp PRIVATE src)
# Parsed once instead of in every source: the Qt, standard and reflect-cpp
# headers that two or more of the app's sources include, counting the
# project headers they pull in (each file took 70-120 s to compile on the
# phone; two since 2026-11-16, the user's request for a heavier PCH, which
# brought in Qt Multimedia's and Qt Quick's). Third-party headers only: a
# project header here would rebuild every source at each edit. The QML
# modules have one of their own (cmake/unity.cmake). The last group (the
# user's request of 2026-11-18) is what fewer sources include, even only one
# (libcurl, SQLite, Qt Network, ...): every source is in a unity block since
# 2026-11-20, and cmake/unity_blocks.py may put any of them in any block, so
# their headers are parsed once here instead of in whichever block.
target_precompile_headers(MediaPlayerApp PRIVATE
    # The C++ standard library nearly whole (2026-11-20), the newer headers
    # where the library has them; the lines below keep what the sources use.
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/pch_std.h"
    <algorithm>
    <atomic>
    <cstddef>
    <cstdint>
    <deque>
    <functional>
    <map>
    <memory>
    <optional>
    <stop_token>
    <string>
    <utility>
    <vector>
    <array>
    <bit>
    <cmath>
    <ranges>
    <span>
    <type_traits>
    <sys/resource.h>
    <QtGlobal>
    <QAbstractListModel>
    <QAnyStringView>
    <QByteArray>
    <QByteArrayView>
    <QChar>
    <QCryptographicHash>
    <QDate>
    <QImageIOHandler>
    <QJSEngine>
    <QLatin1Char>
    <QMediaMetaData>
    <QMetaEnum>
    <QQuickWindow>
    <QRandomGenerator>
    <QStringView>
    <QTimeZone>
    <QVideoFrame>
    <QVideoSink>
    <QCoreApplication>
    <QDateTime>
    <QDir>
    <QDirListing>
    <QElapsedTimer>
    <QFile>
    <QFileInfo>
    <QFileSystemWatcher>
    <QGuiApplication>
    <QHash>
    <QImage>
    <QImageReader>
    <QList>
    <QLocale>
    <QMediaPlayer>
    <QMetaObject>
    <QMimeDatabase>
    <QMimeType>
    <QModelIndex>
    <QMutex>
    <QMutexLocker>
    <QObject>
    <QPointer>
    <QQuickAsyncImageProvider>
    <QQuickImageResponse>
    <QRegularExpression>
    <QSet>
    <QSettings>
    <QSize>
    <QStandardPaths>
    <QString>
    <QStringList>
    <QThread>
    <QThreadPool>
    <QTimer>
    <QUrl>
    <QVariant>
    <QVariantList>
    <QVariantMap>
    <QWaitCondition>
    <qqmlregistration.h>
    <rfl/json.hpp>
    "$<$<PLATFORM_ID:Android>:<QJniEnvironment$<ANGLE-R>>"
    "$<$<PLATFORM_ID:Android>:<QJniObject$<ANGLE-R>>"
    # What fewer sources include.
    <cstdio>
    <cstdlib>
    <expected>
    <mutex>
    <numeric>
    <QCommandLineParser>
    <QHostAddress>
    <QIODevice>
    <QJSValue>
    <QProcess>
    <QQmlApplicationEngine>
    <QSortFilterProxyModel>
    <QTcpServer>
    <QTcpSocket>
    <QUrlQuery>
    <QUuid>
    <QtPlugin>
    <curl/curl.h>
    <sqlite3.h>
    <webp/decode.h>
    "$<$<PLATFORM_ID:Android>:<jni.h$<ANGLE-R>>"
    # The rest of what the app's sources include (the user's request of
    # 2026-11-20: every header the project uses in the PCH). Measured that
    # day: in For you's block the PCH already held every header it parsed,
    # its 53 s being the optimizer (29 s) and templates instantiated
    # (rfl::json::read, 12 s), which no PCH keeps; these spare the blocks
    # that include them a parse each. Not the image plugins' (QImageIOPlugin,
    # avif, jxl, LibRaw): other targets, one source each. The Android-only
    # ones and the debug app's are added below, where those are known.
    <limits>
    <random>
    <string_view>
    <malloc.h>
    <unistd.h>
    <QBuffer>
    <QClipboard>
    <QDebug>
    <QDesktopServices>
    <QEvent>
    <QInputMethod>
    <QJsonArray>
    <QJsonDocument>
    <QJsonObject>
    <QJsonValue>
    <QLatin1String>
    <QLatin1StringView>
    <QMediaFormat>
    <QMetaProperty>
    <QPixmapCache>
    <QPointF>
    <QQmlEngine>
    <QQmlParserStatus>
    <QQuickItem>
    <QQuickTextureFactory>
    <QRectF>
    <QSGRendererInterface>
    <QSaveFile>
    <QScreen>
    <QSignalBlocker>
    <QTime>
    <QTransform>
    <QTranslator>
    <QVideoFrameFormat>
    <QtLogging>
    <QtMath>
    <QtTypes>
    <rfl/DefaultIfMissing.hpp>
    <webp/encode.h>
)
# Without the PCH's timestamp in it, ccache can reuse the objects built with
# it (its documentation asks for this with clang); on the target, not in the
# preset's flags, which would replace the ones the NDK's toolchain sets.
# ccache also needs the presets' CCACHE_SLOPPINESS (pch_defines,time_macros):
# until 2026-11-15 it had none, and every source with the PCH was uncacheable
# ("could not use precompiled header"), on the phone and the PC alike.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(MediaPlayerApp PRIVATE
        "SHELL:-Xclang -fno-pch-timestamp")
endif()

# Its own app on the phone, apart from Qt's demo (org.qtproject.example.MediaPlayerApp).
# QT_ANDROID_PACKAGE_NAME is the classes' package, Gradle's namespace (R and
# the JNI names the C++ calls); the installed app is com.rocha.owlview since
# 0.0.1 (2026-11-28), the applicationId of android/build.gradle.kts.
set_target_properties(MediaPlayerApp PROPERTIES
    QT_ANDROID_PACKAGE_NAME "com.example.qtmediaplayer"
    # The manifest's labels come from android/build.gradle.kts's appLabel
    # (the debuggable APK is "OwlView (debug)"); this one only names it to Qt.
    QT_ANDROID_APP_NAME "OwlView"
    # VERSION (cmake/appversion.cmake): a step up with every change; the code
    # grows with it, so each APK installs over the last (OwlView from 0.0.1;
    # the legacy app, com.example.qtmediaplayer, ended at 0.0.95).
    QT_ANDROID_VERSION_NAME "${MEDIAPLAYER_VERSION}"
    QT_ANDROID_VERSION_CODE "${MEDIAPLAYER_VERSION_CODE}"
    # android/res: the launcher icon (glass panels with the play mark;
    # android/launcher/make_icons.py renders it).
    QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
    QT_ANDROID_APP_ICON "@mipmap/ic_launcher"
    # yt-dlp's library (android/build.gradle.kts) runs libpython.so as a process
    # from the native library dir: the libraries must be extracted there.
    QT_ANDROID_LEGACY_PACKAGING TRUE
    # The newest platform, the same on the phone and in the cloud build
    # (androiddeployqt would otherwise take the newest one installed);
    # androidx.core 1.19 needs 37 or later. The target SDK is Qt's default, 37.
    QT_ANDROID_COMPILE_SDK_VERSION "android-37.1"
    # Android 16 ("Baklava") and later only, like the native code
    # (ANDROID_PLATFORM and the vcpkg triplet arm64-android36 in the presets):
    # the user's choice on 2026-10-20, the app being for their phone.
    QT_ANDROID_MIN_SDK_VERSION 36
)
# Gradle's debug build type makes both debuggable APKs (androiddeployqt runs
# assembleDebug for Debug and, as QT_ANDROID_DEPLOYMENT_TYPE DEBUG says, for
# RelWithDebInfo): their package and label from here, which knows which one
# it is (android/build.gradle.kts reads them). The RelWithDebInfo one has a
# package of its own (the user's request, 2026-11-20), a third app:
# .reldebug since OwlView 0.0.1, the one registered with Google (.relDbg
# before).
if(ANDROID)
    if(CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
        set(debug_suffix ".reldebug")
        set(debug_label "OwlView (reldebug)")
        set(debug_res "res-reldbg")
    else()
        set(debug_suffix ".debug")
        set(debug_label "OwlView (debug)")
        set(debug_res "res-debug")
    endif()
    # debugRes: the folder whose launcher icon overrides the app's (all red
    # for .debug, green for .reldebug).
    file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/android-build/qtmediaplayer.properties
        CONTENT "debugSuffix=${debug_suffix}\ndebugLabel=${debug_label}\ndebugRes=${debug_res}\n")
endif()

qt_add_qml_module(MediaPlayerApp
    URI "io.qt.filenameprovider"
    # PlayerSession's player property is a QMediaPlayer.
    DEPENDENCIES QtMultimedia
)

qt_add_ios_ffmpeg_libraries(MediaPlayerApp)

# Image Board Helper's server speaks the protocol of src/ts/bridge.mts, which
# BridgeServer runs in a QJSEngine from :/ts/bridge.mjs: tsc's output,
# committed, so this build needs no Node (src/ts/package.json makes it; the
# cloud's Tests checks that it is current). tests/CMakeLists.txt embeds it
# the same way.
qt_add_resources(MediaPlayerApp "bridge_protocol"
    PREFIX "/ts"
    BASE "src/ts/dist"
    # debug.mjs: the debug app's routes, which bridge.mjs imports; in the
    # release app too (an import can't be left out), where they stay 404.
    FILES "src/ts/dist/bridge.mjs" "src/ts/dist/debug.mjs"
)

# The translations (AppTranslator): each i18n/qtmediaplayer_<lang>.ts made into
# a .qm by lrelease at build time, built in as :/i18n/qtmediaplayer_<lang>.qm.
# The .ts is updated by hand with lupdate (the command in CLAUDE.md).
qt_add_lrelease(
    TS_FILES "i18n/qtmediaplayer_pt_BR.ts"
    QM_FILES_OUTPUT_VARIABLE mediaplayer_qm_files
)
qt_add_resources(MediaPlayerApp "translations"
    PREFIX "/i18n"
    BASE "${CMAKE_CURRENT_BINARY_DIR}"
    FILES ${mediaplayer_qm_files}
)

# TLS is mbedTLS's, built into FFmpeg (https streams) and libcurl (links'
# thumbnails); yt-dlp's Python brings its own. Nothing here calls Qt's TLS (the
# app uses no Qt Network), so KDAB's prebuilt OpenSSL, which only Qt's
# qopensslbackend loaded, left the APK on 2026-11-14 (4.6 MB).
if(ANDROID)
    # The in-app file browser (FileBrowser) reads the phone's storage itself,
    # with "All files access" switched on in Settings.
    qt_add_android_permission(MediaPlayerApp
        NAME android.permission.MANAGE_EXTERNAL_STORAGE)
    # The gallery's permissions (Android 13+), asked at start (PlayerActivity):
    # with them the storage shows its videos, music and pictures, and "All
    # files access" is asked only when an action needs it.
    foreach(permission READ_MEDIA_VIDEO READ_MEDIA_AUDIO READ_MEDIA_IMAGES
            READ_MEDIA_VISUAL_USER_SELECTED)
        qt_add_android_permission(MediaPlayerApp
            NAME android.permission.${permission})
    endforeach()
    # The special accesses the settings panel lists (AppAccess, the user's
    # request of 2026-11-16), each switched on its own Settings screen:
    # media management, modifying system settings, usage access, drawing over
    # other apps and Wi-Fi control. Most are for later work.
    foreach(permission MANAGE_MEDIA WRITE_SETTINGS PACKAGE_USAGE_STATS
            SYSTEM_ALERT_WINDOW CHANGE_WIFI_STATE ACCESS_WIFI_STATE)
        qt_add_android_permission(MediaPlayerApp
            NAME android.permission.${permission})
    endforeach()
    # DownloadService and ReduceService (android/src/…): foreground services
    # with a progress notification and a wake lock, while yt-dlp downloads
    # and while a video is reduced (mediaProcessing on Android 15+).
    # PlaybackService: playback in the background with its notification
    # (mediaPlayback), and the request to leave battery optimization.
    # BridgeService: Image Board Helper's server kept answering in the
    # background (specialUse).
    foreach(permission FOREGROUND_SERVICE FOREGROUND_SERVICE_DATA_SYNC
            FOREGROUND_SERVICE_MEDIA_PROCESSING FOREGROUND_SERVICE_MEDIA_PLAYBACK
            FOREGROUND_SERVICE_SPECIAL_USE
            WAKE_LOCK POST_NOTIFICATIONS REQUEST_IGNORE_BATTERY_OPTIMIZATIONS)
        qt_add_android_permission(MediaPlayerApp
            NAME android.permission.${permission})
    endforeach()
endif()

add_subdirectory(Config)
add_subdirectory(MediaControls)
add_subdirectory(MediaPlayer)

# The debug bridge (docs/superpowers/specs/2026-11-18-ponte-de-debug-design.md):
# /debug/* on the app's server, to read the app and drive it. On in the
# debug app's presets and the Termux ones, off in the release app, where
# DebugBridge has no behaviour. Its taps go through QTest's injection (an
# event sent straight to the window never reaches a list's drag), so the
# debug app links Qt Test.
option(MEDIAPLAYER_DEBUG_BRIDGE "Answer /debug/* on the app's server" OFF)
if(MEDIAPLAYER_DEBUG_BRIDGE)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    target_sources(MediaPlayerApp PRIVATE src/debuglog.h src/debuglog.cpp)
    target_compile_definitions(MediaPlayerApp PRIVATE MEDIAPLAYER_DEBUG_BRIDGE)
    target_link_libraries(MediaPlayerApp PRIVATE Qt6::Test)
    # In the PCH with the rest (only the debug app links Qt Test).
    target_precompile_headers(MediaPlayerApp PRIVATE <QTest>)
endif()

# The QML preview build (preset termux-preview, ./buildApk.py --preview): QML
# debugging on, so qmlpreview can swap edited .qml files into the running
# app; the preset also turns qmlcachegen off (QT_QML_NO_CACHEGEN), or the
# compiled QML in the binary would win over the swapped files.
option(MEDIAPLAYER_QML_PREVIEW "Let qmlpreview reload QML live" OFF)
if(MEDIAPLAYER_QML_PREVIEW)
    target_compile_definitions(MediaPlayerApp PRIVATE QT_QML_DEBUG)
endif()

# QML compiled to bytecode only, by default: qmlcachegen's ahead-of-time C++
# for the bindings took 70-120 s a file to compile on the phone (Main.qml
# became 600 KB of C++). The presets *-max turn it back on.
option(MEDIAPLAYER_QML_AOT "Compile QML bindings to C++ (slow to build)" OFF)
if(NOT MEDIAPLAYER_QML_AOT)
    set_target_properties(Config MediaControls MediaPlayer PROPERTIES
        QT_QMLCACHEGEN_ARGUMENTS --only-bytecode)
else()
    # The C++ qmlcachegen makes is mostly calls into Qt's QML runtime: -O3 and
    # ThinLTO bought little there and were half of the -max build (1685 of
    # 3479 s, 2026-10-25, docs/otimizacoes-2026-10-25.md, item 14). These
    # targets hold only that code; the app's own sources keep both. The last
    # -O on the line wins over the preset's -O3. Still to check with the QML
    # profiler that the bindings didn't slow down.
    set_target_properties(Config MediaControls MediaPlayer PROPERTIES
        INTERPROCEDURAL_OPTIMIZATION OFF)
    target_compile_options(Config PRIVATE -O1)
    target_compile_options(MediaControls PRIVATE -O1)
    target_compile_options(MediaPlayer PRIVATE -O1)
endif()

# The AVIF reader, as Qt's image format plugins are made; main.cpp imports it
# (Q_IMPORT_PLUGIN), so QImageReader and QML's Image find it.
qt_add_plugin(qavif STATIC
    CLASS_NAME AvifPlugin
    PLUGIN_TYPE imageformats
)
target_sources(qavif PRIVATE
    src/avifhandler.h
    src/avifhandler.cpp
    src/avif.json
)
target_link_libraries(qavif PRIVATE Qt6::Gui avif)

# JPEG XL and RAW readers, likewise. libjxl's static libraries need what its
# .pc files list privately (highway, brotli, lcms2): the STATIC_ variables.
qt_add_plugin(qjxl STATIC
    CLASS_NAME JxlPlugin
    PLUGIN_TYPE imageformats
)
target_sources(qjxl PRIVATE
    src/jxlhandler.h
    src/jxlhandler.cpp
    src/jxl.json
)
target_include_directories(qjxl PRIVATE ${JXL_STATIC_INCLUDE_DIRS})
target_compile_options(qjxl PRIVATE ${JXL_STATIC_CFLAGS_OTHER})
# PUBLIC: qjxl is static, so the -l flags reach the app's link, and the
# folder they are in must too.
target_link_directories(qjxl PUBLIC ${JXL_STATIC_LIBRARY_DIRS})
target_link_libraries(qjxl PRIVATE Qt6::Gui ${JXL_STATIC_LIBRARIES})

qt_add_plugin(qraw STATIC
    CLASS_NAME RawPlugin
    PLUGIN_TYPE imageformats
)
target_sources(qraw PRIVATE
    src/rawhandler.h
    src/rawhandler.cpp
    src/raw.json
)
# The thread-safe build: thumbnails decode on two threads.
target_link_libraries(qraw PRIVATE Qt6::Gui libraw::raw_r)

# HEIC/HEIF through Android's own decoder (HeifDecoder.java): Android only.
if(ANDROID)
    qt_add_plugin(qheif STATIC
        CLASS_NAME HeifPlugin
        PLUGIN_TYPE imageformats
    )
    target_sources(qheif PRIVATE
        src/heifhandler.h
        src/heifhandler.cpp
        src/heif.json
    )
    target_link_libraries(qheif PRIVATE Qt6::Gui Qt6::Core)
    target_link_libraries(MediaPlayerApp PRIVATE qheif)
endif()

# Videos past the hardware decoder reduced to 1080p (ReduceManager): the
# engine of VideoReducer (~/VideoReducer, MIT, LICENSES/MIT.txt) in
# src/reduce/. Its size rule (probe.cpp) everywhere; the rest on Android only,
# against the app's own FFmpeg (below) and the NDK's MediaCodec (libmediandk).
add_library(vreduce_plan STATIC
    src/reduce/probe.hpp
    src/reduce/probe.cpp
)
target_link_libraries(MediaPlayerApp PRIVATE vreduce_plan)
if(ANDROID)
    add_library(vreduce_core STATIC
        src/reduce/audio.hpp
        src/reduce/audio.cpp
        src/reduce/av.hpp
        src/reduce/av.cpp
        src/reduce/decode.hpp
        src/reduce/decode.cpp
        src/reduce/encode_mediacodec.hpp
        src/reduce/encode_mediacodec.cpp
        src/reduce/input.hpp
        src/reduce/input.cpp
        src/reduce/mux.hpp
        src/reduce/mux.cpp
        src/reduce/pipeline.hpp
        src/reduce/pipeline.cpp
        src/reduce/policy.hpp
        src/reduce/policy.cpp
        src/reduce/progress.hpp
        src/reduce/progress.cpp
        src/reduce/queue.hpp
        src/reduce/scale.hpp
        src/reduce/scale.cpp
    )
    # The app's own FFmpeg (2026-10-20): vcpkg's 9.0.2 (vcpkg.json, shared by
    # the triplet), in place of the one Qt Multimedia ships, which is built
    # without assembly (--disable-asm, Qt's install-ffmpeg-android.sh), for API
    # 24, without dav1d, libvpx or libxml2. Same names and ABI (libavcodec 63),
    # so Qt's FFmpeg plugin loads it unchanged: androiddeployqt copies the extra
    # libs after Qt's own and overwrites them, being newer. With NEON assembly,
    # AV1 (dav1d) and VP9 (libvpx) in software, DASH (libxml2) and OpenSSL
    # built in for https.
    set(app_ffmpeg "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
    target_include_directories(vreduce_core SYSTEM PUBLIC "${app_ffmpeg}/include")
    set(app_ffmpeg_libs)
    foreach(lib avcodec avformat avutil swscale swresample)
        add_library(AppFFmpeg::${lib} SHARED IMPORTED)
        set_target_properties(AppFFmpeg::${lib} PROPERTIES
            IMPORTED_LOCATION "${app_ffmpeg}/lib/lib${lib}.so")
        target_link_libraries(vreduce_core PUBLIC AppFFmpeg::${lib})
        list(APPEND app_ffmpeg_libs "${app_ffmpeg}/lib/lib${lib}.so")
    endforeach()
    set_property(TARGET MediaPlayerApp APPEND PROPERTY
        QT_ANDROID_EXTRA_LIBS ${app_ffmpeg_libs})
    target_link_libraries(vreduce_core PUBLIC vreduce_plan mediandk)
    target_link_libraries(MediaPlayerApp PRIVATE vreduce_core)
    # FrameGrabber's frames past the hardware decoder, by this FFmpeg.
    target_sources(MediaPlayerApp PRIVATE src/softframes.h src/softframes.cpp)
    # The NDK's APerformanceHint (FrameHint).
    target_link_libraries(MediaPlayerApp PRIVATE android)
    # Their headers in the app's PCH with the rest: FFmpeg's through a
    # wrapper that gives them their extern "C".
    target_precompile_headers(MediaPlayerApp PRIVATE
        <android/performance_hint.h>
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/pch_ffmpeg.h")
endif()

target_link_libraries(MediaPlayerApp PRIVATE
    qavif
    qjxl
    qraw
    Qt6::Core
    Qt6::Svg
    Qt6::Quick
    Qt6::Multimedia
    Qt6::Network
    fmt::fmt
    reflectcpp::reflectcpp
    TagLib::tag
    Exiv2::exiv2lib
    CURL::libcurl
    WebP::webp
    unofficial::sqlite3::sqlite3
    MediaControlsplugin
    MediaPlayerplugin
    Configplugin
)

# The project's own C/C++ targets, which the format and ast targets below
# act on.
set(MEDIAPLAYER_CXX_TARGETS
    MediaPlayerApp qavif qjxl qraw qheif vreduce_plan vreduce_core)
find_package(Python3 COMPONENTS Interpreter QUIET)
# gallery-dl for the image boards' posts (GalleryDl.kt): gallery-dl and
# requests as pure-Python wheels, pinned in android/gallerydl/requirements.txt,
# in one zip among the APK's assets (android-build/gallerydl-assets, which
# build.gradle reads), made again only when the pins change.
if(ANDROID)
    if(NOT Python3_Interpreter_FOUND)
        message(FATAL_ERROR "gallery-dl's zip needs Python 3 and pip")
    endif()
    set(gallerydl_zip
        "${CMAKE_BINARY_DIR}/android-build/gallerydl-assets/gallerydl.zip")
    add_custom_command(OUTPUT "${gallerydl_zip}"
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/gallerydl_zip.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/android/gallerydl/requirements.txt"
            "${gallerydl_zip}" "${CMAKE_BINARY_DIR}/gallerydl-wheels"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/android/gallerydl/requirements.txt"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/gallerydl_zip.py"
        COMMENT "gallery-dl's zip for the APK"
        VERBATIM)
    add_custom_target(gallerydl_zip ALL DEPENDS "${gallerydl_zip}")
    add_dependencies(MediaPlayerApp gallerydl_zip)
endif()
find_package(Git QUIET)
find_program(CLANG_FORMAT clang-format)

# Google style (.clang-format) on every C/C++ source, cmake/format.py:
# cmake --build <dir> --target format, or format-check to only look. With
# MEDIAPLAYER_AUTO_FORMAT each build formats first (a file open in Emacs then
# changes under it); the cloud's preset turns it off, its clang-format being
# another version.
option(MEDIAPLAYER_AUTO_FORMAT "Run clang-format on the sources at each build"
    ON)
if(Python3_FOUND AND Git_FOUND AND CLANG_FORMAT)
    add_custom_target(format
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/cmake/format.py
            ${CMAKE_SOURCE_DIR} ${CLANG_FORMAT}
        COMMENT "clang-format on the sources"
        VERBATIM
    )
    add_custom_target(format-check
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/cmake/format.py
            ${CMAKE_SOURCE_DIR} ${CLANG_FORMAT} --check
        COMMENT "Checking the sources' format"
        VERBATIM
    )
    if(MEDIAPLAYER_AUTO_FORMAT)
        foreach(target IN LISTS MEDIAPLAYER_CXX_TARGETS)
            if(TARGET ${target})
                add_dependencies(${target} format)
            endif()
        endforeach()
    endif()
endif()

# clang-tidy (.clang-tidy) on src/, cmake/tidy.py: cmake --build <dir> --target
# tidy, which prints the findings and a count per check. With
# MEDIAPLAYER_TIDY_ON_BUILD every compile of src/ runs it too (about twice the
# build time); off until the code is clean of the forbidden casts, which are
# then errors. It loads the build's PCH, so its clang must be the compiler's:
# Termux's clang-tidy and the patched NDK's clang are both Termux's clang.
find_program(CLANG_TIDY clang-tidy)
option(MEDIAPLAYER_TIDY_ON_BUILD "Run clang-tidy on src/ at each compile" OFF)
if(Python3_FOUND AND CLANG_TIDY)
    add_custom_target(tidy
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/cmake/tidy.py all
            ${CMAKE_BINARY_DIR}/clangd/compile_commands.json ${CMAKE_SOURCE_DIR}
            --clang-tidy ${CLANG_TIDY} --jobs 3
        COMMENT "clang-tidy on src/"
        USES_TERMINAL
        VERBATIM
    )
    foreach(target IN LISTS MEDIAPLAYER_CXX_TARGETS)
        if(TARGET ${target})
            add_dependencies(tidy ${target})
            if(MEDIAPLAYER_TIDY_ON_BUILD)
                set_property(TARGET ${target} PROPERTY CXX_CLANG_TIDY
                    ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/cmake/tidy.py
                    compile ${CMAKE_SOURCE_DIR} ${CLANG_TIDY})
            endif()
        endif()
    endforeach()
endif()

# Clang ASTs of src/, for clang-check, clang-query and other tools, apart from
# the build: cmake --build <dir> --target ast (cmake/emit_ast.py, which says
# how to read one). The targets come first, for the generated sources and the
# PCH the ASTs build on.
if(Python3_FOUND)
    add_custom_target(ast
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/cmake/emit_ast.py
            ${CMAKE_BINARY_DIR}/clangd/compile_commands.json ${CMAKE_SOURCE_DIR}
            ${CMAKE_BINARY_DIR}/ast 3
        COMMENT "Clang ASTs of src/ in ${CMAKE_BINARY_DIR}/ast"
        USES_TERMINAL
        VERBATIM
    )
    foreach(target IN LISTS MEDIAPLAYER_CXX_TARGETS)
        if(TARGET ${target})
            add_dependencies(ast ${target})
        endif()
    endforeach()
endif()

install(TARGETS MediaPlayerApp
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_qml_app_script(
    TARGET MediaPlayerApp
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
    DEPLOY_USER_QML_MODULES_ON_UNSUPPORTED_PLATFORM
)
install(SCRIPT ${deploy_script})

# Unity blocks of every source, and the QML modules' PCH.
include(cmake/unity.cmake)
