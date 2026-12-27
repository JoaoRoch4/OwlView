cmake_minimum_required(VERSION 3.16)

project(MediaPlayer LANGUAGES CXX)

# The app's version, from VERSION (cmake/appversion.cmake): not project()'s
# VERSION, which qt_add_qml_module would take for its modules' versions.
include(cmake/appversion.cmake)
include(cmake/profiler.cmake)

# The source folders of src/, each an include directory by its whole path
# (cmake/sourcedirs.cmake; the configure stops if two headers share a name).
include(cmake/sourcedirs.cmake)
include(cmake/nologmacros.cmake)
owl_refuse_log_macros("${CMAKE_SOURCE_DIR}/src")
owl_source_dirs(OWL_SOURCE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src)

# The app's addresses: src/core/addresses.h's macros, read here too
# (cmake/addresses.cmake) for the Kotlin classes' package and, on Android,
# what Gradle hands the Kotlin and the manifest (qtmediaplayer.properties).
include(cmake/addresses.cmake)

# Clang's thread-safety analysis as errors (OWL_THREAD_SAFETY_FLAGS,
# cmake/threadsafety.cmake; the annotations: src/core/threadsafety.h).
include(cmake/threadsafety.cmake)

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

# Symbols by hand (the user, 2026-12-11: "debug preserva, release estripa").
# A Release link strips everything: the app's own -gline-tables-only and the
# debug info vcpkg's static libraries bring in (the NDK compiles them with
# -g). .dynsym stays, and JNI, Qt's loader and androiddeployqt need nothing
# else. Debug and RelWithDebInfo keep their symbols, and Gradle keeps them in
# those APKs (android/build.gradle.kts). Before every target, which take link
# options when made. MEDIAPLAYER_KEEP_SYMBOLS keeps them in a Release link too,
# for perf to name the functions (x11.yml's perf input; the user, 2026-12-20:
# "compila a versao de linux e faz um perf").
option(MEDIAPLAYER_KEEP_SYMBOLS "Keep the symbols in a Release link (for perf)" OFF)
if(NOT MEDIAPLAYER_KEEP_SYMBOLS)
    add_link_options("$<$<CONFIG:Release>:LINKER:--strip-all>")
endif()

# The Release APK's library shows main alone (the user, 2026-12-23: "Faz o
# -fvisibility=hidden … no realese"). Hidden, a call inside the library goes
# straight to its function, and the linker drops what nothing calls: until
# then 27,000 names, the static libraries' too, were kept for whoever might
# ask. The flag is for the code compiled here; cmake/exports.map (below, at
# MediaPlayerApp) hides the libraries'. Debug and RelWithDebInfo stay as they
# are: their crash reports keep every name. Before every target.
string(COMPARE EQUAL "${CMAKE_SYSTEM_NAME}-${CMAKE_BUILD_TYPE}"
    "Android-Release" MEDIAPLAYER_HIDDEN)
if(MEDIAPLAYER_HIDDEN)
    set(CMAKE_C_VISIBILITY_PRESET hidden)
    set(CMAKE_CXX_VISIBILITY_PRESET hidden)
    set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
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
include(${CMAKE_CURRENT_LIST_DIR}/cmake/sqlitefts5.cmake)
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
# What the processor's cores are (processor.cpp), for the video's statistics
# (the user, 2026-12-24: "Baixa o CPU-ID pelo vcpackage"). BSD-2-Clause.
find_package(cpuid CONFIG REQUIRED)
# What a file holds, for the one info window: owl-stl's owl::fileinfo, with
# FFmpeg, TagLib and Exiv2 all on (cmake/owl.cmake compiles owl-stl into .a
# files, and stops the configure if one is off). After the
# two finds above: it reuses their TagLib::tag and Exiv2::exiv2lib.
include(cmake/owl.cmake)
owl_add_owl()

qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(MediaPlayerApp
    src/main.cpp
    src/core/devoptions.h
    src/core/devoptions.cpp
    src/connection/bridge/bridgeserver.h
    src/connection/bridge/bridgeserver.cpp
    src/android/app/appexit.h
    src/android/app/appexit.cpp
    src/android/app/bridgetile.h
    src/android/app/bridgetile.cpp
    src/android/app/powerstate.h
    src/android/app/powerstate.cpp
    src/jobs/downloadmanager.h
    src/jobs/downloadmanager.cpp
    src/jobs/tagscan.h
    src/jobs/tagscan.cpp
    src/jobs/tagwalk.h
    src/jobs/tagwalk.cpp
    src/presentation/ui/clipboard.h
    src/presentation/ui/clipboard.cpp
    src/core/enumor.h
    src/storage/documents.h
    src/storage/documents.cpp
    src/storage/selection.h
    src/storage/selection.cpp
    src/storage/fileactions.h
    src/storage/fileactions.cpp
    src/storage/filebrowser.h
    src/storage/filebrowser.cpp
    src/media/thumbs/framegrabber.h
    src/media/thumbs/framegrabber.cpp
    src/android/screen/haptics.h
    src/android/screen/haptics.cpp
    src/presentation/ui/keyboard.h
    src/presentation/ui/keyboard.cpp
    src/connection/web/curlcerts.h
    src/connection/web/curlcerts.cpp
    src/storage/folderpicker.h
    src/storage/folderpicker.cpp
    src/connection/web/filefetch.h
    src/connection/web/filefetch.cpp
    src/connection/web/byteranges.h
    src/connection/web/byteranges.cpp
    src/connection/web/streamfetch.h
    src/connection/web/streamfetch.cpp
    src/connection/web/mp4pair.h
    src/connection/web/mp4pair.cpp
    src/connection/web/streampair.h
    src/connection/web/streampair.cpp
    src/connection/web/imagefetch.h
    src/connection/web/imagefetch.cpp
    src/android/jnicall.h
    src/presentation/ui/justify.h
    src/presentation/ui/justify.cpp
    src/android/screen/pictureinpicture.h
    src/android/screen/pictureinpicture.cpp
    src/android/screen/camerahole.h
    src/android/screen/camerahole.cpp
    src/android/screen/screenbrightness.h
    src/android/screen/screenbrightness.cpp
    src/android/screen/systemgestures.h
    src/android/screen/systemgestures.cpp
    src/presentation/ui/hittest.h
    src/presentation/ui/hittest.cpp
    src/presentation/style/colors.h
    src/presentation/style/colors.cpp
    src/presentation/style/icons.h
    src/presentation/style/icons.cpp
    src/presentation/style/draw.h
    src/presentation/style/draw.cpp
    src/presentation/style/drawwindows.h
    src/presentation/style/drawwindows.cpp
    src/presentation/style/drawtext.h
    src/presentation/style/drawtext.cpp
    src/presentation/style/textvalues.h
    src/presentation/style/lamp.h
    src/presentation/style/lamp.cpp
    src/presentation/style/render.h
    src/presentation/style/render.cpp
    src/presentation/style/staticvalues.h
    src/presentation/ui/headerrow.h
    src/presentation/ui/headerrow.cpp
    src/presentation/ui/tabs.h
    src/presentation/ui/tabs.cpp
    src/presentation/demo/cubeworld.h
    src/presentation/demo/cubeworld.cpp
    src/presentation/demo/environment.h
    src/presentation/demo/environment.cpp
    src/presentation/demo/cubeview.h
    src/presentation/demo/cubeview.cpp
    src/presentation/ui/appinfo.h
    src/presentation/ui/appinfo.cpp
    src/presentation/ui/credits.h
    src/presentation/ui/credits.cpp
    src/presentation/style/animations.h
    src/presentation/style/animations.cpp
    src/connection/link/linkresolver.h
    src/connection/link/linkresolver.cpp
    src/connection/link/linkanswer.h
    src/connection/link/linkanswer.cpp
    src/connection/link/listpages.h
    src/connection/link/listpages.cpp
    src/library/database/mediaindex.h
    src/library/database/mediaindex.cpp
    src/library/database/filetags.h
    src/library/database/filetags.cpp
    src/library/home/homefeed.h
    src/library/home/homefeed.cpp
    src/library/home/homeviewmodes.h
    src/library/home/homeviewmodes.cpp
    src/library/home/homeitems.h
    src/library/home/homestream.h
    src/library/home/homestream.cpp
    src/presentation/ui/masonrylayout.h
    src/presentation/ui/masonrylayout.cpp
    src/library/post/postname.h
    src/library/post/postname.cpp
    src/library/post/posttags.h
    src/library/post/posttags.cpp
    src/library/post/tagfile.h
    src/library/post/tagfile.cpp
    src/library/post/gifxmp.h
    src/library/post/gifxmp.cpp
    src/connection/gallery/gallerydl.h
    src/connection/gallery/gallerydl.cpp
    src/connection/gallery/boardlogins.h
    src/connection/gallery/boardlogins.cpp
    src/connection/gallery/tagapi.h
    src/connection/gallery/tagapi.cpp
    src/library/post/postimport.h
    src/library/post/postimport.cpp
    src/core/localaddress.h
    src/core/localaddress.cpp
    src/core/preferences.h
    src/core/preferences.cpp
    src/core/settingswriter.h
    src/core/settingswriter.cpp
    src/core/memorydump.h
    src/core/memorydump.cpp
    src/android/app/applocale.h
    src/android/app/applocale.cpp
    src/android/app/screenlock.h
    src/android/app/screenlock.cpp
    src/presentation/ui/apptranslator.h
    src/presentation/ui/apptranslator.cpp
    src/media/playback/imageinfo.h
    src/media/playback/longpicture.h
    src/media/playback/imageinfo.cpp
    src/presentation/ui/inforows.h
    src/library/historylist.h
    src/library/historylist.cpp
    src/storage/foldermedia.h
    src/storage/foldermedia.cpp
    src/library/database/mediaentry.h
    src/library/database/mediaentry.cpp
    src/library/medialist.h
    src/library/reorderable.h
    src/library/medialists.h
    src/library/medialists.cpp
    src/library/medialist.cpp
    src/library/playlist/m3ufile.h
    src/library/playlist/m3ufile.cpp
    src/media/playback/mediainfo.h
    src/media/playback/mediainfo.cpp
    src/media/info/infopage.h
    src/media/info/infowriter.h
    src/media/info/infowriter.cpp
    src/media/info/inforeader.h
    src/media/info/inforeader.cpp
    src/presentation/ui/info.h
    src/presentation/ui/info.cpp
    src/media/formats/fileicons.h
    src/media/formats/fileicons.cpp
    src/media/formats/foldericons.h
    src/media/formats/foldericons.cpp
    src/media/formats/mediakind.h
    src/media/formats/rawformats.h
    src/media/formats/mediakind.cpp
    src/media/images/animatedpicture.h
    src/media/images/animatedpicture.cpp
    src/media/images/stripreader.h
    src/media/images/stripreader.cpp
    src/android/notify/medianotification.h
    src/android/notify/medianotification.cpp
    src/android/notify/latestcall.h
    src/android/notify/latestcall.cpp
    src/android/notify/progressnotification.h
    src/android/notify/progressnotification.cpp
    src/presentation/ui/memorycare.h
    src/presentation/ui/memorycare.cpp
    src/library/onlinelist.h
    src/library/onlinelist.cpp
    src/android/app/openwith.h
    src/android/app/openwith.cpp
    src/media/playback/playersession.h
    src/media/playback/playersession.cpp
    src/media/playback/stillpicture.h
    src/media/playback/stillpicture.cpp
    src/media/formats/stillness.h
    src/media/thumbs/sidereader.h
    src/media/playback/stagestrip.h
    src/media/playback/stagestrip.cpp
    src/media/playback/neighbours.h
    src/media/playback/neighbours.cpp
    src/media/playback/videocover.h
    src/media/playback/videocover.cpp
    src/media/playback/playerrest.h
    src/media/playback/playerrest.cpp
    src/media/playback/buffergate.h
    src/media/playback/buffergate.cpp
    src/media/playback/streambuffer.h
    src/media/playback/streambuffer.cpp
    src/media/playback/boostlimiter.h
    src/media/playback/boostlimiter.cpp
    src/media/playback/soundboost.h
    src/media/playback/soundboost.cpp
    src/library/playlist/playlistmodel.h
    src/library/playlist/playlistmodel.cpp
    src/library/playlist/playqueue.h
    src/library/playlist/playqueue.cpp
    src/library/playlist/playlistdata.h
    src/library/playlist/playlistlibrary.h
    src/library/playlist/playlistlibrary.cpp
    src/library/home/positionbook.h
    src/library/home/positionbook.cpp
    src/library/playlist/playlistsearch.h
    src/library/playlist/playlistsearch.cpp
    src/library/entryorder.h
    src/library/entryorder.cpp
    src/library/database/mediadb.h
    src/library/database/mediadb.cpp
    src/library/database/tagentry.h
    src/library/database/tagcache.h
    src/library/database/tagcache.cpp
    src/library/database/sqlrow.h
    src/library/search/searchquery.h
    src/library/search/searchquery.cpp
    src/library/search/tagbrowser.h
    src/library/search/tagbrowser.cpp
    src/library/search/searchscore.h
    src/library/search/searchscore.cpp
    src/library/search/searchservice.h
    src/library/search/searchservice.cpp
    src/library/search/tagscope.h
    src/library/search/tagscope.cpp
    src/library/search/tagsuggestions.h
    src/library/search/tagsuggestions.cpp
    src/library/search/savedsearches.h
    src/library/search/savedsearches.cpp
    src/android/notify/notifications.h
    src/android/notify/notifications.cpp
    src/jobs/reducemanager.h
    src/jobs/reducemanager.cpp
    src/library/playlist/snapshotqueue.h
    src/library/playlist/snapshotqueue.cpp
    src/media/thumbs/holdplaces.h
    src/media/thumbs/liftedframes.h
    src/media/thumbs/liftedframes.cpp
    src/media/thumbs/scenepreview.h
    src/library/seendata.h
    src/library/seedlists.h
    src/library/seedlists.cpp
    src/media/thumbs/scenepreview.cpp
    src/connection/bridge/knownposts.h
    src/connection/bridge/knownposts.cpp
    src/connection/bridge/scriptbridge.h
    src/connection/bridge/scriptbridge.cpp
    src/connection/bridge/appline.h
    src/connection/bridge/appline.cpp
    src/connection/bridge/bridgeapp.h
    src/connection/bridge/bridgeapp.cpp
    src/connection/bridge/bridgehost.h
    src/connection/bridge/bridgehost.cpp
    src/connection/bridge/protocolapp.h
    src/connection/bridge/protocolapp.cpp
    src/connection/bridge/logstream.h
    src/connection/bridge/logstream.cpp
    src/connection/bridge/systemreports.h
    src/connection/bridge/systemreports.cpp
    src/connection/bridge/debugbridge.h
    src/connection/bridge/debugbridge.cpp
    src/media/thumbs/seekpreview.h
    src/media/thumbs/seekpreview.cpp
    src/core/statefile.h
    src/core/statefile.cpp
    src/core/statecodec.h
    src/core/qtreflect.h
    src/media/thumbs/thumbnailer.h
    src/media/thumbs/thumbnailer.cpp
    src/media/thumbs/thumbservice.h
    src/media/thumbs/thumbservice.cpp
    src/media/thumbs/thumbcache.h
    src/media/thumbs/thumbcache.cpp
    src/media/thumbs/thumbpages.h
    src/media/thumbs/thumbpages.cpp
    src/media/thumbs/aheadplan.h
    src/media/thumbs/aheadplan.cpp
    src/media/thumbs/notificationart.h
    src/media/thumbs/notificationart.cpp
    src/media/thumbs/compressedtexture.h
    src/media/thumbs/compressedtexture.cpp
    src/media/stats/framestats.h
    src/media/stats/framestats.cpp
    src/media/stats/gputimer.h
    src/media/stats/gputimer.cpp
    src/media/stats/usage.h
    src/media/stats/usage.cpp
    src/media/stats/videostats.h
    src/media/stats/videostats.cpp
    src/media/stats/framegraph.h
    src/media/stats/framegraph.cpp
    src/media/thumbs/gpuformats.h
    src/media/thumbs/gpuformats.cpp
    src/media/thumbs/gpuastc.h
    src/media/thumbs/gpuastc.cpp
    src/core/threadpriority.h
    src/presentation/ui/timetext.h
    src/presentation/ui/timetext.cpp
    src/presentation/ui/emojinames.h
    src/presentation/ui/emojinames.cpp
    src/presentation/ui/tilelayout.h
    src/presentation/ui/tilelayout.cpp
    src/presentation/ui/tileviewmodes.h
    src/presentation/ui/tileviewmodes.cpp
    src/presentation/ui/viewmodes.h
    src/presentation/ui/viewmodes.cpp
    src/storage/viewtops.h
    src/storage/viewtops.cpp
    src/storage/volumes.h
    src/storage/volumes.cpp
    src/connection/web/ytdlp.h
    src/connection/web/ytdlp.cpp
    src/connection/web/ytdlpattempts.h
    src/connection/web/ytdlpattempts.cpp
    src/storage/treepath.h
    src/storage/treepath.cpp
    src/connection/link/linkname.h
    src/connection/link/linkname.cpp
    src/connection/link/linkprompt.h
    src/connection/link/linkprompt.cpp
    src/connection/link/linkkinds.h
    src/connection/link/linkkinds.cpp
    src/android/app/appaccess.h
    src/android/app/appaccess.cpp
    src/presentation/ui/backstack.h
    src/presentation/ui/backstack.cpp
    src/presentation/ui/uisounds.h
    src/presentation/ui/uisounds.cpp
    src/media/playback/framepacing.h
    src/media/playback/framepacing.cpp
    src/media/playback/videoaspect.h
    src/media/playback/videoaspect.cpp
    src/android/screen/immersive.h
    src/android/screen/immersive.cpp
    src/core/deviceinfo.h
    src/core/deviceinfo.cpp
    src/core/processor.h
    src/core/processor.cpp
    src/core/logfile.h
    src/core/logfile.cpp
    src/core/logexport.h
    src/core/logexport.cpp
    src/core/modalthread.h
    src/core/modalthread.cpp
    src/core/threadwatch.h
    src/core/threadwatch.cpp
    src/core/loopbeat.h
    src/core/loopbeat.cpp
    src/android/app/logcat.h
    src/android/app/logcat.cpp
    src/android/app/mainthread.h
    src/android/app/mainthread.cpp
    src/core/applog/applog.h
    src/core/applog/applog.cpp
    src/core/applog/applogcalls.h
    src/core/applog/categories.h
    src/core/commands/appcommands.h
    src/core/commands/appcommands.cpp
    src/core/profiler/sampler.h
    src/core/profiler/sampler.cpp
    src/core/profiler/symbols.h
    src/core/profiler/symbols.cpp
    src/core/profiler/calltree.h
    src/core/profiler/calltree.cpp
    src/core/profiler/stacktext.h
    src/core/profiler/stacktext.cpp
    src/core/profiler/profiler.h
    src/core/profiler/profiler.cpp
    src/core/applog/ringfeed.h
    src/presentation/logwindow/logmodel.h
    src/presentation/logwindow/logmodel.cpp
    src/core/appversion.h
    src/core/appversion.cpp
    src/core/addresses.h
    src/core/creditlinks.h
    src/core/pathaddresses.h
    src/core/resourceaddresses.h
    src/core/serveraddresses.h
    src/core/webaddresses.h
    src/core/owl.h
    src/core/threadsafety.h
    src/media/playback/screenrate.h
    src/media/playback/screenrate.cpp
    src/android/screen/framehint.h
    src/android/screen/framehint.cpp
    src/media/thumbs/previewrub.h
    src/media/thumbs/previewrub.cpp
    src/library/database/devicelist.h
    src/library/database/devicelist.cpp
)
# The generated QML type registrations include the headers by name, as the
# sources do: every folder of src/ (OWL_SOURCE_DIRS, cmake/sourcedirs.cmake).
target_include_directories(MediaPlayerApp PRIVATE ${OWL_SOURCE_DIRS})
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
    <owl/serial/serial.h>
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
target_compile_options(MediaPlayerApp PRIVATE ${OWL_THREAD_SAFETY_FLAGS})

# Its own app on the phone, apart from Qt's demo (org.qtproject.example.MediaPlayerApp).
# QT_ANDROID_PACKAGE_NAME is the classes' package, Gradle's namespace (R and
# the JNI names the C++ calls), OWL_JAVA_PACKAGE of src/core/addresses.h; the
# installed app is OWL_APP_ID (com.rocha.owlview since 0.0.1, 2026-11-28),
# which android/build.gradle.kts takes from qtmediaplayer.properties as its
# applicationId.
# The APK's minSdk is the native code's level, the presets' ANDROID_PLATFORM.
string(REGEX REPLACE "^android-" "" OWL_ANDROID_MIN_SDK "${ANDROID_PLATFORM}")
set_target_properties(MediaPlayerApp PROPERTIES
    QT_ANDROID_PACKAGE_NAME "${OWL_JAVA_PACKAGE}"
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
    # The newest stable platform, Android 17's 37.2 since 2026-12-20 (the user:
    # "Usa o sdk do android 17"), the same on the phone and in the cloud build
    # (androiddeployqt would otherwise take the newest one installed);
    # androidx.core 1.19 needs 37 or later. The target SDK is Qt's default, 37.
    QT_ANDROID_COMPILE_SDK_VERSION "android-37.2"
    # The native code's level (ANDROID_PLATFORM in the presets): Android 17
    # (37) in the phone's build since 2026-12-20, when the phone got it (the
    # user: "mantém o mínimo 37 e depois a gente ajusta"); still Android 16
    # (36) in the cloud's and the PC's. The vcpkg libraries stay at 36
    # everywhere (the triplet arm64-android36). Android 16 and later was the
    # user's choice on 2026-10-20, the app being for their phone.
    QT_ANDROID_MIN_SDK_VERSION "${OWL_ANDROID_MIN_SDK}"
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
    # for .debug, green for .reldebug). Then every address of
    # src/core/addresses.h by its macro's name (cmake/addresses.cmake), which
    # Gradle makes BuildConfig fields and manifest placeholders of.
    set(address_lines "")
    foreach(name IN LISTS OWL_ADDRESS_NAMES)
        string(APPEND address_lines "${name}=${${name}}\n")
    endforeach()
    file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/android-build/qtmediaplayer.properties
        CONTENT "debugSuffix=${debug_suffix}\ndebugLabel=${debug_label}\ndebugRes=${debug_res}\n${address_lines}"
        @ONLY)
    # androiddeployqt copies android/ into android-build/ and never deletes
    # there: a Kotlin file moved or removed from android/src stays in the
    # copy and Gradle still compiles it. On 2026-12-03 the classes went from
    # com.example.qtmediaplayer to com.rocha.owlview, and the old copies,
    # with R and BuildConfig no longer in their package, stopped the build.
    # Everything in android-build/src comes from android/src (androiddeployqt
    # writes there only what it makes again on every run).
    set(built_sources "${CMAKE_BINARY_DIR}/android-build/src")
    file(GLOB_RECURSE built_kotlin RELATIVE "${built_sources}"
        "${built_sources}/*.kt" "${built_sources}/*.java")
    foreach(source IN LISTS built_kotlin)
        if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/android/src/${source}")
            message(STATUS "android-build/src/${source}: gone from android/src, removed")
            file(REMOVE "${built_sources}/${source}")
        endif()
    endforeach()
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

# The ASTC 4x4 encoder's compute shaders (GpuAstc: the blocks, and each level
# of a pyramid from the one before), read at run time and translated by
# owl::gl (the vkl's vkg): GLSL ES 3.10 with vkg's header.
qt_add_resources(MediaPlayerApp "shaders"
    PREFIX "/shaders"
    BASE "src/media/thumbs"
    FILES "src/media/thumbs/astc4x4.comp.gles" "src/media/thumbs/halve.comp.gles"
)
# The OpenGL ES demo's shaders and its stone (CubeView): what a test takes too.
include(cmake/cubedemo.cmake)
owl_add_cube_demo(MediaPlayerApp)
# The video's statistics' ground and graph (FrameGraph), the same way.
qt_add_resources(MediaPlayerApp "graph_shaders"
    PREFIX "/shaders"
    BASE "src/media/stats"
    FILES "src/media/stats/framegraph.vert.gles"
        "src/media/stats/framegraph.frag.gles"
)

# The emoji that stand for a file's name, as curves (drawEmojiAsCurves).
qt_add_resources(MediaPlayerApp "emoji_font"
    PREFIX "/fonts"
    BASE "src/presentation/ui/emoji"
    FILES "src/presentation/ui/emoji/owl-emoji.ttf"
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

# Everyone's credits and licences, the libraries' as vcpkg has them.
include(cmake/credits.cmake)
owl_add_credits(MediaPlayerApp)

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
    # The phone's lock before `blur on` goes off (ScreenLock.kt). Android
    # gives it with the installation, unasked.
    qt_add_android_permission(MediaPlayerApp
        NAME android.permission.USE_BIOMETRIC)
    # Live updates: the progress notifications above asking Android 16 to
    # keep them on top (Notices.kt; the user, 2026-12-23: "E mostrar
    # atualizações ao vivo em alertas"). Declared is enough; the user's
    # switch is in the settings panel (AppAccess).
    qt_add_android_permission(MediaPlayerApp
        NAME android.permission.POST_PROMOTED_NOTIFICATIONS)
    # Nearby devices (the user, 2026-12-23: "dispositivos por perto"), one
    # question of Android's asked from the settings panel (AppAccess.kt).
    # Neither scan is used to learn where the phone is, so no location
    # permission is needed. The local network is Android 17's, which refuses
    # an app without it any address of the phone's own network.
    foreach(permission BLUETOOTH_CONNECT BLUETOOTH_ADVERTISE
            ACCESS_LOCAL_NETWORK)
        qt_add_android_permission(MediaPlayerApp
            NAME android.permission.${permission})
    endforeach()
    foreach(permission BLUETOOTH_SCAN NEARBY_WIFI_DEVICES)
        qt_add_android_permission(MediaPlayerApp
            NAME android.permission.${permission}
            ATTRIBUTES usesPermissionFlags neverForLocation)
    endforeach()
    # DUMP (the user, 2026-12-14: "Pede a permissao de dump no manifesto"),
    # for the debug bridge that agents find by dumpsys (BridgeService.kt).
    # The app needs none to be dumped: the shell running dumpsys holds it.
    # Android grants it to no app at install (signature|privileged|
    # development): only adb's `pm grant <package> android.permission.DUMP`.
    qt_add_android_permission(MediaPlayerApp
        NAME android.permission.DUMP)
endif()

# The QML modules live under qml/ (2026-12-16, the user: "troca o nome da
# pasta para QML"); each builds into a folder named after its URI, which
# qmllint and qmlls take for the import path.
add_subdirectory(qml/config Config)
add_subdirectory(qml/controls MediaControls)
add_subdirectory(qml/ui Ui)

# The debug bridge (docs/superpowers/specs/2026-11-18-ponte-de-debug-design.md):
# /debug/* on a listener of its own beside the script's server
# (BridgeServer), to read the app and drive it. On in the .debug and
# .reldebug apps' presets and the Termux ones, off in the release app, where
# DebugBridge has no behaviour. Its taps go through QTest's injection (an
# event sent straight to the window never reaches a list's drag), so the
# debug app links Qt Test.
# The debug bridge in every app since 2026-12-14 (the user: "Coloca o
# server de debug em todas as versões"): off until --debug-bridge, with its
# token where only the app and the shell reach it. Its taps go through
# QTest's injection (an event sent straight to the window never reaches a
# list's drag), so the app links Qt Test.
find_package(Qt6 REQUIRED COMPONENTS Test)
target_link_libraries(MediaPlayerApp PRIVATE Qt6::Test)
# In the PCH with the rest.
target_precompile_headers(MediaPlayerApp PRIVATE <QTest>)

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
# The *-maxxxl presets want speed only (the user, 2026-12-11: "deixa -O3 sem
# conservação de tamanho só velocidade"): the QML modules' AOT C++ keeps the
# preset's -O3 and ThinLTO, whatever the build costs.
option(MEDIAPLAYER_QML_FULL_OPT
    "With MEDIAPLAYER_QML_AOT: build the QML C++ at the preset's -O3 and LTO, not -O1 (slowest)" OFF)
if(NOT MEDIAPLAYER_QML_AOT)
    set_target_properties(Config MediaControls Ui PROPERTIES
        QT_QMLCACHEGEN_ARGUMENTS --only-bytecode)
elseif(NOT MEDIAPLAYER_QML_FULL_OPT)
    # The C++ qmlcachegen makes is mostly calls into Qt's QML runtime: -O3 and
    # ThinLTO bought little there and were half of the -max build (1685 of
    # 3479 s, 2026-10-25, docs/otimizacoes-2026-10-25.md, item 14). These
    # targets hold only that code; the app's own sources keep both. The last
    # -O on the line wins over the preset's -O3. Still to check with the QML
    # profiler that the bindings didn't slow down.
    set_target_properties(Config MediaControls Ui PROPERTIES
        INTERPROCEDURAL_OPTIMIZATION OFF)
    target_compile_options(Config PRIVATE -O1)
    target_compile_options(MediaControls PRIVATE -O1)
    target_compile_options(Ui PRIVATE -O1)
endif()

# The AVIF reader, as Qt's image format plugins are made; main.cpp imports it
# (Q_IMPORT_PLUGIN), so QImageReader and QML's Image find it.
qt_add_plugin(qavif STATIC
    CLASS_NAME AvifPlugin
    PLUGIN_TYPE imageformats
)
target_sources(qavif PRIVATE
    src/media/formats/avifhandler.h
    src/media/formats/avifhandler.cpp
    src/media/formats/avif.json
)
target_link_libraries(qavif PRIVATE Qt6::Gui avif)

# JPEG XL and RAW readers, likewise. libjxl's static libraries need what its
# .pc files list privately (highway, brotli, lcms2): the STATIC_ variables.
qt_add_plugin(qjxl STATIC
    CLASS_NAME JxlPlugin
    PLUGIN_TYPE imageformats
)
target_sources(qjxl PRIVATE
    src/media/formats/jxlhandler.h
    src/media/formats/jxlhandler.cpp
    src/media/formats/jxl.json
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
    src/media/formats/rawhandler.h
    src/media/formats/rawhandler.cpp
    src/media/formats/raw.json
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
        src/media/formats/heifhandler.h
        src/media/formats/heifhandler.cpp
        src/media/formats/heif.json
    )
    target_link_libraries(qheif PRIVATE Qt6::Gui Qt6::Core)
    # The Kotlin class it calls is named in src/core/addresses.h.
    target_include_directories(qheif PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core)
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
        src/reduce/deinterlace.hpp
        src/reduce/deinterlace.cpp
        src/reduce/scenecut.hpp
        src/reduce/scenecut.cpp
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
    target_link_libraries(vreduce_core PUBLIC vreduce_plan mediandk owl::owl)
    target_link_libraries(MediaPlayerApp PRIVATE vreduce_core)
    # FrameGrabber's frames past the hardware decoder, by this FFmpeg.
    target_sources(MediaPlayerApp PRIVATE src/media/thumbs/softframes.h src/media/thumbs/softframes.cpp)
    # And SeekPreview's, all of them.
    target_compile_definitions(MediaPlayerApp PRIVATE OWL_SOFT_FRAMES)
    # The NDK's APerformanceHint (FrameHint).
    target_link_libraries(MediaPlayerApp PRIVATE android)
    # Their headers in the app's PCH with the rest: FFmpeg's through a
    # wrapper that gives them their extern "C".
    target_precompile_headers(MediaPlayerApp PRIVATE
        <android/performance_hint.h>
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/pch_ffmpeg.h")
endif()

if(MEDIAPLAYER_HIDDEN)
    target_link_options(MediaPlayerApp PRIVATE
        "LINKER:--version-script=${CMAKE_CURRENT_SOURCE_DIR}/cmake/exports.map")
    set_property(TARGET MediaPlayerApp APPEND PROPERTY
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/exports.map")
endif()

# The app's own sounds, libsounds.a (UiSounds plays them).
add_subdirectory(src/presentation/sounds sounds)

target_link_libraries(MediaPlayerApp PRIVATE
    sounds
    qavif
    qjxl
    qraw
    Qt6::Core
    Qt6::Svg
    Qt6::Quick
    Qt6::Multimedia
    Qt6::Network
    reflectcpp::reflectcpp
    TagLib::tag
    Exiv2::exiv2lib
    owl::owl
    owl::fileinfo
    owl::image
    owl::texture
    owl::gl
    owl::glesk
    owl::serial
    owl::qt-core
    owl::qt-log
    owl::qt-async
    cpuid::cpuid
    CURL::libcurl
    WebP::webp
    unofficial::sqlite3::sqlite3
    MediaControlsplugin
    Uiplugin
    Configplugin
)

# The project's own C/C++ targets, which the format and ast targets below
# act on.
set(MEDIAPLAYER_CXX_TARGETS
    MediaPlayerApp sounds qavif qjxl qraw qheif vreduce_plan vreduce_core)
find_package(Python3 COMPONENTS Interpreter QUIET)
# gallery-dl for the image boards' posts (GalleryDl.kt), from GitHub and
# built into the APK at every build, as yt-dlp below (the user, 2026-12-14:
# "Baixe o repo do gallerydl e coloque um binario compilado no apk igual
# ytpdl"): cmake/gallerydl_zipapp.py fetches the ref, and puts the
# gallery_dl package (bytecode at -OO, stored) with its dependencies
# (requests and what it needs, pinned in android/gallerydl/requirements.txt,
# each from its own GitHub repository at the pin's tag since 2026-12-20: "O
# gallerydl do gh") in one zip, made by make (android/gallerydl/Makefile),
# among the APK's assets (android-build/
# gallerydl-assets, which build.gradle reads). The same commit and pins: only
# a fetch. Offline the last zip stays; with none, the gallery-dl pinned there
# and its dependencies from PyPI (pip's only use).
if(ANDROID)
    if(NOT Python3_Interpreter_FOUND)
        message(FATAL_ERROR "gallery-dl's and yt-dlp's zips need Python 3")
    endif()
    set(gallerydl_zip "${CMAKE_BINARY_DIR}/android-build/gallerydl-assets/gallerydl.zip")
    set(MEDIAPLAYER_GALLERYDL_REF "master" CACHE STRING
        "gallery-dl's ref on GitHub for the APK: a branch, a tag, a commit, or latest (the newest release)")
    add_custom_target(gallerydl_zip ALL
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/gallerydl_zipapp.py"
            --ref "${MEDIAPLAYER_GALLERYDL_REF}"
            --requirements "${CMAKE_CURRENT_SOURCE_DIR}/android/gallerydl/requirements.txt"
            --work "${CMAKE_BINARY_DIR}/gallerydl"
            --out "${gallerydl_zip}"
        BYPRODUCTS "${gallerydl_zip}"
        COMMENT "gallery-dl from GitHub (${MEDIAPLAYER_GALLERYDL_REF}) for the APK"
        VERBATIM)

    # yt-dlp from GitHub, built into the APK at every build (the user,
    # 2026-12-12: "que seja o github como fonte e seja compilado durante a
    # compilação do app, não pelo maven"): cmake/ytdlp_zipapp.py fetches the
    # ref, has yt-dlp's own Makefile make the zipapp (make yt-dlp-extra; since
    # 2026-12-20, "compilar o gallerydl e ytpdl com o make"), writes it again
    # (bytecode at -OO, stored)
    # into android-build/ytdlp-res/raw/ytdlp, which Gradle prefers to
    # youtubedl-android's own (a folder of its own, which build.gradle.kts
    # reads: androiddeployqt deletes from android-build/res/ what android/res/
    # doesn't have, so until 2026-12-22 the file was gone before Gradle ran); the app never updates it at run time
    # (ytdlp.cpp). Every build, since the ref may have moved: with the same
    # commit it only fetches; offline the last one stays.
    set(MEDIAPLAYER_YTDLP_REF "master" CACHE STRING
        "yt-dlp's ref on GitHub for the APK: a branch, a tag, a commit, or latest (the newest release)")
    set(ytdlp_zip "${CMAKE_BINARY_DIR}/android-build/ytdlp-res/raw/ytdlp")
    add_custom_target(ytdlp_zipapp ALL
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ytdlp_zipapp.py"
            --ref "${MEDIAPLAYER_YTDLP_REF}"
            --work "${CMAKE_BINARY_DIR}/ytdlp"
            --out "${ytdlp_zip}"
        BYPRODUCTS "${ytdlp_zip}"
        COMMENT "yt-dlp from GitHub (${MEDIAPLAYER_YTDLP_REF}) for the APK"
        VERBATIM)
    # The ffmpeg and ffprobe yt-dlp joins HD video and audio with: FFmpeg's
    # own programs (vcpkg.json), on the player's libraries. Until 2026-12-23
    # youtubedl-android brought a whole other FFmpeg for it, 35 MB of the APK
    # (the user: "troca o FFmpeg do yt-dlp pelo do player"). A folder of
    # their own, which build.gradle.kts reads as a second jniLibs:
    # QT_ANDROID_EXTRA_LIBS would have Qt load each when the app starts.
    add_executable(ffmpeg_launcher src/android/ffmpeg/ffmpeglauncher.cpp)
    set_target_properties(ffmpeg_launcher PROPERTIES
        AUTOMOC OFF AUTORCC OFF AUTOUIC OFF)
    target_link_options(ffmpeg_launcher PRIVATE -static-libstdc++)
    set(ffmpeg_tools_dir
        "${CMAKE_BINARY_DIR}/android-build/ffmpeg-libs/${ANDROID_ABI}")
    set(ffmpeg_tools)
    set(ffmpeg_tools_from)
    set(ffmpeg_tools_copies)
    foreach(pair IN ITEMS
            "${app_ffmpeg}/lib/libavdevice.so|libavdevice.so"
            "${app_ffmpeg}/lib/libavfilter.so|libavfilter.so"
            "${app_ffmpeg}/tools/ffmpeg/ffmpeg|libffmpeg_tool.so"
            "${app_ffmpeg}/tools/ffmpeg/ffprobe|libffprobe_tool.so"
            "$<TARGET_FILE:ffmpeg_launcher>|libffmpeg.so"
            "$<TARGET_FILE:ffmpeg_launcher>|libffprobe.so")
        string(REPLACE "|" ";" pair "${pair}")
        list(GET pair 0 from)
        list(GET pair 1 name)
        list(APPEND ffmpeg_tools "${ffmpeg_tools_dir}/${name}")
        list(APPEND ffmpeg_tools_from "${from}")
        list(APPEND ffmpeg_tools_copies COMMAND
            "${CMAKE_COMMAND}" -E copy "${from}" "${ffmpeg_tools_dir}/${name}")
    endforeach()
    add_custom_command(OUTPUT ${ffmpeg_tools}
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${ffmpeg_tools_dir}"
        ${ffmpeg_tools_copies}
        DEPENDS ${ffmpeg_tools_from} ffmpeg_launcher
        COMMENT "yt-dlp's ffmpeg and ffprobe, on the player's libraries"
        VERBATIM)
    add_custom_target(ffmpeg_tools DEPENDS ${ffmpeg_tools})
    # The debuggable APKs carry the NDK's lldb-server (the user, 2026-12-25:
    # "instala lldb dentro do apk debug", "e reldeb"): tools/lldb.sh starts it
    # there, as the app, and nothing is copied to the phone. A program under a
    # library's name, the only kind Android installs with leave to run; in a
    # folder only the debug source set reads (build.gradle.kts), so the
    # release can't have it.
    set(lldb_server)
    if(CMAKE_BUILD_TYPE MATCHES "^(Debug|RelWithDebInfo)$")
        file(GLOB ndk_lldb_server
            "${ANDROID_NDK}/toolchains/llvm/prebuilt/*/lib/clang/*/lib/linux/aarch64/lldb-server")
        if(ndk_lldb_server)
            list(GET ndk_lldb_server 0 ndk_lldb_server)
            set(lldb_server
                "${CMAKE_BINARY_DIR}/android-build/lldb-libs/${ANDROID_ABI}/liblldb-server.so")
            get_filename_component(lldb_server_dir "${lldb_server}" DIRECTORY)
            add_custom_command(OUTPUT "${lldb_server}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${lldb_server_dir}"
                COMMAND "${CMAKE_COMMAND}" -E copy "${ndk_lldb_server}" "${lldb_server}"
                DEPENDS "${ndk_lldb_server}"
                COMMENT "The NDK's lldb-server for the debuggable APK"
                VERBATIM)
            add_custom_target(lldb_server DEPENDS "${lldb_server}")
        else()
            message(WARNING "${ANDROID_NDK} has no lldb-server for aarch64: "
                "this debuggable APK goes without it (tools/lldb.sh needs it)")
        endif()
    endif()
    # Before the APK's step, not before the app's sources: as dependencies of
    # MediaPlayerApp, its PCH and every block waited for both fetches (the
    # user, 2026-12-22: "PCH ele só é compilado lá na frente"). The APK's
    # command waits for this target, which Qt makes in a deferred call when
    # this file ends. Qt puts that call back at the end of the queue while it
    # waits for another of its own, so this one queues itself again too,
    # until the target is there. The APK's command also depends on both files:
    # a new yt-dlp, gallery-dl or ffmpeg makes the APK again, the same one doesn't
    # (the scripts leave the file alone then).
    function(mediaplayer_zips_before_apk tries)
        if(TARGET MediaPlayerApp_prepare_apk_dir)
            add_dependencies(MediaPlayerApp_prepare_apk_dir
                ffmpeg_tools gallerydl_zip ytdlp_zipapp)
            if(TARGET lldb_server)
                add_dependencies(MediaPlayerApp_prepare_apk_dir lldb_server)
            endif()
            add_custom_command(
                OUTPUT "${CMAKE_BINARY_DIR}/android-build/MediaPlayerApp.apk"
                APPEND DEPENDS "${gallerydl_zip}" "${ytdlp_zip}" ${ffmpeg_tools}
                    ${lldb_server})
        elseif(tries GREATER 0)
            math(EXPR tries "${tries} - 1")
            cmake_language(EVAL CODE
                "cmake_language(DEFER CALL mediaplayer_zips_before_apk ${tries})")
        else()
            message(FATAL_ERROR "Qt made no MediaPlayerApp_prepare_apk_dir: "
                "yt-dlp's and gallery-dl's zips must come before the APK's step")
        endif()
    endfunction()
    cmake_language(DEFER CALL mediaplayer_zips_before_apk 10)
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
