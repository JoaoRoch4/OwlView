cmake_minimum_required(VERSION 3.16)

project(MediaPlayer LANGUAGES CXX)

# C++23, the user's standard for their projects (unset, clang used gnu++17).
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Quick QuickControls2 Svg Multimedia)
# From vcpkg.json, built by Termux's vcpkg for arm64-android (the preset).
find_package(fmt CONFIG REQUIRED)
# Reads yt-dlp's JSON into a struct (LinkResolver).
find_package(reflectcpp CONFIG REQUIRED)

qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(MediaPlayerApp
    src/main.cpp
    src/filebrowser.h
    src/filebrowser.cpp
    src/framegrabber.h
    src/framegrabber.cpp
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
)
# The generated QML type registrations include the headers by name.
target_include_directories(MediaPlayerApp PRIVATE src)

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
endif()

add_subdirectory(Config)
add_subdirectory(MediaControls)
add_subdirectory(MediaPlayer)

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
