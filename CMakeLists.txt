cmake_minimum_required(VERSION 3.24)

project(MediaPlayer LANGUAGES CXX)

# C++23, the user's standard for their projects (unset, clang used gnu++17).
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Quick QuickControls2 Svg Multimedia)
# From vcpkg.json, built by Termux's vcpkg for the android and termux presets.
# Elsewhere (the linux preset) the system's, else cloned from GitHub at the
# versions of vcpkg's baseline (vcpkg-configuration.json) and built with the
# app: Fedora and Arch package fmt, not reflect-cpp.
include(FetchContent)
FetchContent_Declare(fmt
    GIT_REPOSITORY https://github.com/fmtlib/fmt.git
    GIT_TAG 12.2.0
    GIT_SHALLOW TRUE
    FIND_PACKAGE_ARGS CONFIG
)
# Reads yt-dlp's JSON into a struct (LinkResolver). Built from GitHub, it uses
# the yyjson and ctre it bundles.
FetchContent_Declare(reflectcpp
    GIT_REPOSITORY https://github.com/getml/reflect-cpp.git
    GIT_TAG v0.25.0
    GIT_SHALLOW TRUE
    FIND_PACKAGE_ARGS CONFIG
)
FetchContent_MakeAvailable(fmt reflectcpp)

qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(MediaPlayerApp
    src/main.cpp
    src/downloadmanager.h
    src/downloadmanager.cpp
    src/clipboard.h
    src/fileactions.h
    src/fileactions.cpp
    src/filebrowser.h
    src/filebrowser.cpp
    src/framegrabber.h
    src/framegrabber.cpp
    src/haptics.h
    src/haptics.cpp
    src/jnicall.h
    src/systemgestures.h
    src/systemgestures.cpp
    src/linkresolver.h
    src/linkresolver.cpp
    src/mediainfo.h
    src/mediainfo.cpp
    src/mediakind.h
    src/mediakind.cpp
    src/playersession.h
    src/playersession.cpp
    src/playlistmodel.h
    src/playlistmodel.cpp
    src/playlistsearch.h
    src/playlistsearch.cpp
    src/scenepreview.h
    src/scenepreview.cpp
    src/seekpreview.h
    src/seekpreview.cpp
    src/thumbnailer.h
    src/thumbnailer.cpp
    src/ytdlp.h
    src/ytdlp.cpp
)
# The generated QML type registrations include the headers by name.
target_include_directories(MediaPlayerApp PRIVATE src)
# Parsed once instead of in every source: the Qt headers nearly all of
# src/*.cpp include (each file took 70-120 s to compile on the phone).
target_precompile_headers(MediaPlayerApp PRIVATE
    <QAbstractListModel>
    <QHash>
    <QList>
    <QMediaPlayer>
    <QMutex>
    <QObject>
    <QSettings>
    <QString>
    <QThread>
    <QUrl>
    <QVariant>
    <qqmlregistration.h>
    "$<$<PLATFORM_ID:Android>:<QJniEnvironment$<ANGLE-R>>"
    "$<$<PLATFORM_ID:Android>:<QJniObject$<ANGLE-R>>"
)

# Its own app on the phone, apart from Qt's demo (org.qtproject.example.MediaPlayerApp).
set_target_properties(MediaPlayerApp PROPERTIES
    QT_ANDROID_PACKAGE_NAME "com.example.qtmediaplayer"
    QT_ANDROID_APP_NAME "Media Player"
    # android/res: the launcher icon (Qt logo with a play badge).
    QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
    QT_ANDROID_APP_ICON "@mipmap/ic_launcher"
    # yt-dlp's library (android/build.gradle) runs libpython.so as a process
    # from the native library dir: the libraries must be extracted there.
    QT_ANDROID_LEGACY_PACKAGING TRUE
    # The newest platform, the same on the phone and in the cloud build
    # (androiddeployqt would otherwise take the newest one installed);
    # androidx.core 1.19 needs 37 or later. The target SDK is Qt's default, 37.
    QT_ANDROID_COMPILE_SDK_VERSION "android-37.1"
)

qt_add_qml_module(MediaPlayerApp
    URI "io.qt.filenameprovider"
    # PlayerSession's player property is a QMediaPlayer.
    DEPENDENCIES QtMultimedia
)

qt_add_ios_ffmpeg_libraries(MediaPlayerApp)

# FFmpeg's https (and Qt's TLS) loads OpenSSL 3 at run time, and Qt for Android
# doesn't ship it: without it every https URL fails with "I/O error". KDAB's
# prebuilt libssl_3.so and libcrypto_3.so go into the APK (ANDROID_OPENSSL_ROOT,
# set by the preset, is a sparse clone of github.com/KDAB/android_openssl).
if(ANDROID)
    include(${ANDROID_OPENSSL_ROOT}/android_openssl.cmake)
    add_android_openssl_libraries(MediaPlayerApp)
    # The in-app file browser (FileBrowser) reads the phone's storage itself,
    # with "All files access" switched on in Settings.
    qt_add_android_permission(MediaPlayerApp
        NAME android.permission.MANAGE_EXTERNAL_STORAGE)
    # DownloadService (android/src/…/DownloadService.java): a foreground
    # service with a progress notification and a wake lock, while yt-dlp
    # downloads.
    foreach(permission FOREGROUND_SERVICE FOREGROUND_SERVICE_DATA_SYNC
            WAKE_LOCK POST_NOTIFICATIONS)
        qt_add_android_permission(MediaPlayerApp
            NAME android.permission.${permission})
    endforeach()
endif()

add_subdirectory(Config)
add_subdirectory(MediaControls)
add_subdirectory(MediaPlayer)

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
endif()

target_link_libraries(MediaPlayerApp PRIVATE
    Qt6::Core
    Qt6::Svg
    Qt6::Quick
    Qt6::Multimedia
    fmt::fmt
    reflectcpp::reflectcpp
    MediaControlsplugin
    MediaPlayerplugin
    Configplugin
)

# A Linux desktop's menu entry and icon (KDE, GNOME…); main.cpp names the
# .desktop file, which gives the window its icon under Wayland. The entry runs
# the app by its full path (CMAKE_INSTALL_PREFIX at configure time): a
# session's PATH may lack ~/.local/bin.
if(UNIX AND NOT APPLE AND NOT ANDROID)
    configure_file(linux/com.example.qtmediaplayer.desktop.in
        com.example.qtmediaplayer.desktop @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/com.example.qtmediaplayer.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES linux/com.example.qtmediaplayer.png
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
endif()

install(TARGETS MediaPlayerApp
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

# The install copies Qt next to the app, a folder that runs anywhere: for a Qt
# of its own (online installer, aqt). A distribution's Qt, in /usr, stays the
# system's: copies of its plugins and QML modules would break at its next
# update.
if(QT6_INSTALL_PREFIX STREQUAL "/usr")
    set(bundle_qt_default OFF)
else()
    set(bundle_qt_default ON)
endif()
option(MEDIAPLAYER_BUNDLE_QT "Copy Qt's libraries, plugins and QML into the install"
    ${bundle_qt_default})
if(MEDIAPLAYER_BUNDLE_QT)
    qt_generate_deploy_qml_app_script(
        TARGET MediaPlayerApp
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
        DEPLOY_USER_QML_MODULES_ON_UNSUPPORTED_PLATFORM
    )
    install(SCRIPT ${deploy_script})
endif()
