cmake_minimum_required(VERSION 3.21)

# The app's C++ logic tested on a desktop (or Termux) Qt, apart from the APK:
# each tst_*.cpp is a Qt Test executable built with the app sources it needs.
# The cloud runs them after the APK (build-apk.yml, "host tests"); on the
# phone, natively: cmake --preset termux && cmake --build --preset termux &&
# ctest --preset termux (from this folder).
project(MediaPlayerTests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_AUTOMOC ON)

# Network: Image Board Helper's server (BridgeServer, a QTcpServer).
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Network Qml Quick Test)
# The screen tests load the app's QML modules from the resources, at
# qrc:/qt/qml/<URI> (policy QTP0001), as the app does.
qt_standard_project_setup(REQUIRES 6.8)
find_package(reflectcpp CONFIG REQUIRED)
# The downloads' pictures come through libcurl (filefetch); its tests serve
# them from a web server of their own (httpstub.h), on Qt Network.
find_package(CURL CONFIG REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Network)
# The app's database (MediaDb): what PlaylistSearch and MediaIndex use.
find_package(unofficial-sqlite3 CONFIG REQUIRED)
include(${CMAKE_CURRENT_LIST_DIR}/../cmake/sqlitefts5.cmake)
# The posts' tags inside videos (TagFile).
find_package(taglib CONFIG REQUIRED)
# ... and inside pictures, as XMP.
find_package(exiv2 CONFIG REQUIRED)
# What the processor's cores are (processor.cpp).
find_package(cpuid CONFIG REQUIRED)

set(APP_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src)
# owl-stl, with FFmpeg, TagLib and Exiv2 all on, compiled into .a files as in
# the app (cmake/owl.cmake stops the configure if one is off).
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/owl.cmake)
owl_add_owl()
# Its folders, each an include directory as in the app (cmake/sourcedirs.cmake).
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/sourcedirs.cmake)
owl_source_dirs(OWL_SOURCE_DIRS ${APP_SRC})
# The app's version, as the app reads it (appversion_value.h, here).
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/appversion.cmake)
# The debuggable apps' own profiler, always in the tests (profiler_build.h).
set(MEDIAPLAYER_PROFILER ON CACHE BOOL "The app can profile itself")
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/profiler.cmake)
# Clang's thread-safety analysis as errors, as in the app, on every target
# here: the app's sources compile again in the tests.
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/threadsafety.cmake)
add_compile_options(${OWL_THREAD_SAFETY_FLAGS})
# The tests' fixtures (tests/data/), read where they are.
add_compile_definitions(TESTS_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
# Real HDR10, Dolby Vision, rotated and 360° videos from FFmpeg's FATE suite,
# downloaded into the build folder (tests/data/media/fate.cmake).
include(${CMAKE_CURRENT_SOURCE_DIR}/data/media/fate.cmake)
owl_fetch_fate_samples(${CMAKE_BINARY_DIR}/fate)
add_compile_definitions(TESTS_FATE_DIR="${CMAKE_BINARY_DIR}/fate")

enable_testing()

# add_qt_test(<name> <sources...>): tst_<name>.cpp plus the app sources it
# links, as a CTest test run without a display. The app sources (and the
# stubs) of every test go into one static library, app_under_test, made at
# the end: each was compiled again for each test that named it (200 compiles
# of 39 files, most of the cloud's 15 minutes, 2026-11-16). The linker takes
# from it only what a test uses, as before.
set_property(GLOBAL PROPERTY APP_UNDER_TEST_SOURCES)
function(add_qt_test name)
    set_property(GLOBAL APPEND PROPERTY APP_UNDER_TEST_SOURCES ${ARGN})
    add_executable(tst_${name} tst_${name}.cpp)
    target_include_directories(tst_${name} PRIVATE ${OWL_SOURCE_DIRS})
    target_link_libraries(tst_${name} PRIVATE
        app_under_test
        Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::Test
        reflectcpp::reflectcpp owl::owl owl::serial owl::qt-core
        owl::qt-log owl::qt-async)
    add_test(NAME ${name} COMMAND tst_${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

# What most tests need: the playlist with its state file, and a ThumbService
# that knows nothing (the real one decodes through Android and libwebp).
set(PLAYLIST_SOURCES
    ${APP_SRC}/library/playlist/playlistmodel.h ${APP_SRC}/library/playlist/playlistmodel.cpp
    ${APP_SRC}/library/entryorder.h ${APP_SRC}/library/entryorder.cpp
    ${APP_SRC}/library/database/mediadb.h ${APP_SRC}/library/database/mediadb.cpp
    ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp
    ${APP_SRC}/connection/link/linkname.h ${APP_SRC}/connection/link/linkname.cpp
    ${APP_SRC}/core/statefile.h ${APP_SRC}/core/statefile.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp
    ${APP_SRC}/library/database/mediaentry.h ${APP_SRC}/library/database/mediaentry.cpp
    ${APP_SRC}/library/medialist.h ${APP_SRC}/library/medialist.cpp
    ${APP_SRC}/library/playlist/playqueue.h ${APP_SRC}/library/playlist/playqueue.cpp
    ${APP_SRC}/media/thumbs/thumbservice.h stubs/thumbservice_stub.cpp)

# The search bar's text read into terms (the search by title and tags).
add_qt_test(searchquery ${APP_SRC}/library/search/searchquery.h ${APP_SRC}/library/search/searchquery.cpp)
# The search's points (how many terms a medium meets) and its order.
add_qt_test(searchscore ${APP_SRC}/library/search/searchscore.h ${APP_SRC}/library/search/searchscore.cpp
    ${APP_SRC}/library/search/searchquery.h ${APP_SRC}/library/search/searchquery.cpp)
# The tags of a list's media, for its search by tags (TagScope).
add_qt_test(tagscope ${APP_SRC}/library/search/tagscope.h ${APP_SRC}/library/search/tagscope.cpp
    ${APP_SRC}/library/search/searchscore.h ${APP_SRC}/library/search/searchscore.cpp
    ${APP_SRC}/library/search/searchquery.h ${APP_SRC}/library/search/searchquery.cpp
    ${APP_SRC}/library/database/mediadb.h ${APP_SRC}/library/database/mediadb.cpp
    ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp
    ${APP_SRC}/library/entryorder.h ${APP_SRC}/library/entryorder.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
# The Home's recent and favourite searches (searches.json).
add_qt_test(savedsearches ${APP_SRC}/library/search/savedsearches.h ${APP_SRC}/library/search/savedsearches.cpp
    ${APP_SRC}/library/search/searchquery.h ${APP_SRC}/library/search/searchquery.cpp
    ${APP_SRC}/core/statefile.h ${APP_SRC}/core/statefile.cpp)
# The file browser, the real one (the other tests stub it): on the desktop it
# lists with QDirListing. Compiled here, not in app_under_test, whose stub
# (stubs/filebrowser_stub.cpp) the others take.
add_qt_test(filebrowser ${APP_SRC}/storage/viewtops.h ${APP_SRC}/storage/viewtops.cpp
    ${APP_SRC}/core/statefile.h ${APP_SRC}/core/statefile.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp
    ${APP_SRC}/media/thumbs/thumbservice.h stubs/thumbservice_stub.cpp
    ${APP_SRC}/library/search/tagscope.h ${APP_SRC}/library/search/tagscope.cpp
    ${APP_SRC}/library/search/searchscore.h ${APP_SRC}/library/search/searchscore.cpp
    ${APP_SRC}/library/search/searchquery.h ${APP_SRC}/library/search/searchquery.cpp)
target_sources(tst_filebrowser PRIVATE
    ${APP_SRC}/storage/filebrowser.h ${APP_SRC}/storage/filebrowser.cpp
    ${APP_SRC}/storage/volumes.h ${APP_SRC}/storage/volumes.cpp
    ${APP_SRC}/storage/documents.h ${APP_SRC}/storage/documents.cpp)
# The tags suggested as a word is typed (the database's, or a scope's).
add_qt_test(tagsuggestions ${APP_SRC}/library/search/tagsuggestions.h ${APP_SRC}/library/search/tagsuggestions.cpp
    ${APP_SRC}/library/search/searchquery.h ${APP_SRC}/library/search/searchquery.cpp
    ${APP_SRC}/library/database/mediadb.h ${APP_SRC}/library/database/mediadb.cpp
    ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp
    ${APP_SRC}/library/entryorder.h ${APP_SRC}/library/entryorder.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
add_qt_test(naturalorder)
# gallery-dl's metadata as Hydrus-style tags (the image boards' downloads).
add_qt_test(posttags ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp)
# A file's rule34 post by its name (the tag scan's last way): id and md5.
add_qt_test(postname ${APP_SRC}/library/post/postname.h ${APP_SRC}/library/post/postname.cpp)
# The posts' tags inside the files, each format its own way.
add_qt_test(tagfile ${APP_SRC}/library/post/tagfile.h ${APP_SRC}/library/post/tagfile.cpp
    ${APP_SRC}/library/post/gifxmp.h ${APP_SRC}/library/post/gifxmp.cpp
    ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp)
# gallery-dl in a process of its own (a stand-in script plays it).
add_qt_test(gallerydl ${APP_SRC}/connection/gallery/gallerydl.h ${APP_SRC}/connection/gallery/gallerydl.cpp)
# The APK's gallery-dl zip from its repository (cmake/gallerydl_zipapp.py):
# a local repository and a folder of wheels stand for GitHub and PyPI.
find_package(Python3 COMPONENTS Interpreter)
find_package(Git)
if(Python3_Interpreter_FOUND)
    # The app's unity blocks stay from one build to the next.
    add_test(NAME unity_blocks
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tst_unity_blocks.py
            ${CMAKE_CURRENT_SOURCE_DIR}/../cmake/unity_blocks.py)
    # What finds a JNI name the APK doesn't have.
    add_test(NAME jni_check
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tst_jni_check.py
            ${CMAKE_CURRENT_SOURCE_DIR}/../cmake/jni_check.py)
    # The report of the Kotlin's perf (.github/emulator/kotlin-perf.sh).
    add_test(NAME arttrace
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tst_arttrace.py
            ${CMAKE_CURRENT_SOURCE_DIR}/../.github/emulator/arttrace.py)
    # The scripts' way to Android's shell: adb, else Shizuku.
    add_test(NAME phone_shell
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tst_phone_shell.py)
    # A component's own rule for being seen, not written over where it is used.
    add_test(NAME qml_visible
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tst_qml_visible.py)
    # The app's entries in Android: the manifest's aliases, their names, the
    # places PlayerActivity.kt knows.
    add_test(NAME android_entries
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tst_android_entries.py
            ${CMAKE_CURRENT_SOURCE_DIR}/../android)
endif()
if(Python3_Interpreter_FOUND AND Git_FOUND)
    add_test(NAME gallerydl_zipapp
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tst_gallerydl_zipapp.py
            ${CMAKE_CURRENT_SOURCE_DIR}/../cmake/gallerydl_zipapp.py)
    # The APK's yt-dlp from its repository, by yt-dlp's own Makefile
    # (cmake/ytdlp_zipapp.py): a local repository with a small Makefile.
    add_test(NAME ytdlp_zipapp
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tst_ytdlp_zipapp.py
            ${CMAKE_CURRENT_SOURCE_DIR}/../cmake/ytdlp_zipapp.py)
endif()
# A link opened from another app: asked to watch or download (LinkChoice).
add_qt_test(linkprompt ${APP_SRC}/connection/link/linkprompt.h ${APP_SRC}/connection/link/linkprompt.cpp)
# rule34's API key and login cookie, kept private.
add_qt_test(boardlogins ${APP_SRC}/connection/gallery/boardlogins.h ${APP_SRC}/connection/gallery/boardlogins.cpp
    ${APP_SRC}/core/statefile.h ${APP_SRC}/core/statefile.cpp
    ${APP_SRC}/connection/gallery/gallerydl.h ${APP_SRC}/connection/gallery/gallerydl.cpp)
# A post's import: the tags into the file, then the database.
add_qt_test(postimport ${APP_SRC}/library/post/postimport.h ${APP_SRC}/library/post/postimport.cpp
    ${APP_SRC}/library/post/tagfile.h ${APP_SRC}/library/post/tagfile.cpp
    ${APP_SRC}/library/post/gifxmp.h ${APP_SRC}/library/post/gifxmp.cpp
    ${APP_SRC}/library/database/mediadb.h ${APP_SRC}/library/database/mediadb.cpp
    ${APP_SRC}/library/entryorder.h ${APP_SRC}/library/entryorder.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp
    ${APP_SRC}/connection/link/linkname.h ${APP_SRC}/connection/link/linkname.cpp
    ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp
    ${APP_SRC}/connection/gallery/gallerydl.h ${APP_SRC}/connection/gallery/gallerydl.cpp)
# A GIF's XMP block, which no library writes.
add_qt_test(gifxmp ${APP_SRC}/library/post/gifxmp.h ${APP_SRC}/library/post/gifxmp.cpp)
add_qt_test(localaddress ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp)
add_qt_test(devoptions ${APP_SRC}/core/devoptions.h ${APP_SRC}/core/devoptions.cpp)
add_qt_test(threadpriority ${APP_SRC}/core/threadpriority.h)
# The lock clang's thread-safety analysis knows (threadsafety.h).
add_qt_test(threadsafety ${APP_SRC}/core/threadsafety.h)
# Which thumbnails are made before a frame asks, and when.
add_qt_test(aheadplan
    ${APP_SRC}/media/thumbs/aheadplan.h ${APP_SRC}/media/thumbs/aheadplan.cpp)
# The media notification's picture, made off the GUI thread.
add_qt_test(notificationart
    ${APP_SRC}/media/thumbs/notificationart.h ${APP_SRC}/media/thumbs/notificationart.cpp)
# The notifications' calls to Android, off the GUI thread.
add_qt_test(latestcall
    ${APP_SRC}/android/notify/latestcall.h ${APP_SRC}/android/notify/latestcall.cpp)
add_qt_test(selection ${APP_SRC}/storage/selection.h ${APP_SRC}/storage/selection.cpp)
add_qt_test(thumbqueue ${APP_SRC}/media/thumbs/thumbqueue.h)
add_qt_test(scrubplace ${APP_SRC}/media/thumbs/scrubplace.h)
add_qt_test(thumbprobe ${APP_SRC}/media/thumbs/thumbprobe.h)
add_qt_test(framepacing ${APP_SRC}/media/playback/framepacing.h ${APP_SRC}/media/playback/framepacing.cpp)
# How the video fills its frame, as the paused video's menu chooses
# (2026-11-28).
# The thumbnails' pages on disk, plain and compressed side by side
# (2026-11-28).
# Every thumbnail at once, a thread a core (2026-12-24).
add_qt_test(thumbcache ${APP_SRC}/media/thumbs/thumbcache.h ${APP_SRC}/media/thumbs/thumbcache.cpp
    ${APP_SRC}/android/notify/latestcall.h ${APP_SRC}/android/notify/latestcall.cpp
    ${APP_SRC}/android/notify/progressnotification.h ${APP_SRC}/android/notify/progressnotification.cpp
    ${APP_SRC}/android/notify/notifications.h ${APP_SRC}/android/notify/notifications.cpp
    ${APP_SRC}/core/statefile.h ${APP_SRC}/core/statefile.cpp
    ${APP_SRC}/media/thumbs/thumbservice.h stubs/thumbservice_stub.cpp)
add_qt_test(thumbpages ${APP_SRC}/media/thumbs/thumbpages.h ${APP_SRC}/media/thumbs/thumbpages.cpp)
# The thumbnails' texture factory: a KTX2 page's levels for the GPU (owl::gl).
add_qt_test(compressedtexture ${APP_SRC}/media/thumbs/compressedtexture.h
    ${APP_SRC}/media/thumbs/compressedtexture.cpp
    ${APP_SRC}/media/thumbs/gpuformats.h ${APP_SRC}/media/thumbs/gpuformats.cpp)
# The same factory in a window drawn with OpenGL, where GLES's own functions
# answer for Qt's context (2026-12-23). On UI_GPU_PLATFORM, below.
add_qt_test(gputexture)
# The app's log on disk, a file per run (2026-11-28).
add_qt_test(logfile ${APP_SRC}/core/logfile.h ${APP_SRC}/core/logfile.cpp)
# The log handed to the user as a file, with Android's (2026-12-22), and the
# reader of Android's.
add_qt_test(logexport ${APP_SRC}/core/logexport.h ${APP_SRC}/core/logexport.cpp)
add_qt_test(logcat ${APP_SRC}/android/app/logcat.h ${APP_SRC}/android/app/logcat.cpp)
# A modal's own thread, and the watch over every thread (2026-12-22).
add_qt_test(modalthread ${APP_SRC}/core/modalthread.h ${APP_SRC}/core/modalthread.cpp)
add_qt_test(threadwatch ${APP_SRC}/core/threadwatch.h ${APP_SRC}/core/threadwatch.cpp)
# The debuggable apps' own profiler (2026-12-27): the threads sampled, their
# functions' names, the graph.
add_qt_test(profiler
    ${APP_SRC}/core/profiler/sampler.h ${APP_SRC}/core/profiler/sampler.cpp
    ${APP_SRC}/core/profiler/symbols.h ${APP_SRC}/core/profiler/symbols.cpp
    ${APP_SRC}/core/profiler/calltree.h ${APP_SRC}/core/profiler/calltree.cpp
    ${APP_SRC}/core/profiler/stacktext.h ${APP_SRC}/core/profiler/stacktext.cpp
    ${APP_SRC}/core/profiler/profiler.h ${APP_SRC}/core/profiler/profiler.cpp)
# A loop that isn't ours, Android's main thread's, asked now and then
# (2026-12-23).
add_qt_test(loopbeat ${APP_SRC}/core/loopbeat.h ${APP_SRC}/core/loopbeat.cpp)
# owl-stl's threads, locks and atomics by type, their registry, the watchdog.
add_qt_test(owlwatchdog)
# Its locks, waits and results, for std::jthread and QThread alike.
add_qt_test(owlsync)
# The app's log (src/core/applog): owl-stl's Qt log, the file, the ring.
# Every test links it through app_under_test: the app's code logs with it.
add_qt_test(applog ${APP_SRC}/core/applog/applog.h ${APP_SRC}/core/applog/applog.cpp
    ${APP_SRC}/core/applog/applogcalls.h ${APP_SRC}/core/applog/categories.h)
# What the app runs on, the log's first lines and the command `info`.
add_qt_test(deviceinfo ${APP_SRC}/core/deviceinfo.h ${APP_SRC}/core/deviceinfo.cpp)
# The processor's cores by name, by libcpuid (2026-12-24).
add_qt_test(processor ${APP_SRC}/core/processor.h ${APP_SRC}/core/processor.cpp)
# The video's statistics (2026-12-24): the frames drawn and lost, and what
# the app and the phone use. On screen: tst_ui_statspanel.
add_qt_test(framestats ${APP_SRC}/media/stats/framestats.h ${APP_SRC}/media/stats/framestats.cpp)
add_qt_test(usage ${APP_SRC}/media/stats/usage.h ${APP_SRC}/media/stats/usage.cpp
    ${APP_SRC}/android/app/powerstate.h ${APP_SRC}/android/app/powerstate.cpp)
# The log on a connection of the debug bridge's.
add_qt_test(logstream ${APP_SRC}/connection/bridge/logstream.h
    ${APP_SRC}/connection/bridge/logstream.cpp ${APP_SRC}/core/applog/ringfeed.h)
# The app's commands (src/core/commands): the log window's box and the
# agents' server call one table.
add_qt_test(appcommands ${APP_SRC}/core/commands/appcommands.h ${APP_SRC}/core/commands/appcommands.cpp
    ${APP_SRC}/core/preferences.h ${APP_SRC}/core/preferences.cpp ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp)
# The log window's list (src/presentation/logwindow): the ring's lines in
# batches, the filters, the clipboard.
add_qt_test(logmodel ${APP_SRC}/presentation/logwindow/logmodel.h
    ${APP_SRC}/presentation/logwindow/logmodel.cpp ${APP_SRC}/core/applog/ringfeed.h
    ${APP_SRC}/core/commands/appcommands.h ${APP_SRC}/core/commands/appcommands.cpp
    ${APP_SRC}/core/preferences.h ${APP_SRC}/core/preferences.cpp ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp)
# The app's version (VERSION, through the app's own cmake/appversion.cmake:
# appversion_value.h in this binary dir).
add_qt_test(appversion ${APP_SRC}/presentation/ui/inforows.h ${APP_SRC}/core/appversion.h
    ${APP_SRC}/core/appversion.cpp)
# The app's one light, its glows and shadows (2026-11-28).
add_qt_test(lamp ${APP_SRC}/presentation/style/draw.h ${APP_SRC}/presentation/style/draw.cpp
    ${APP_SRC}/presentation/style/lamp.h ${APP_SRC}/presentation/style/lamp.cpp
    ${APP_SRC}/presentation/style/render.h ${APP_SRC}/presentation/style/render.cpp ${APP_SRC}/presentation/style/staticvalues.h
    ${APP_SRC}/presentation/style/colors.h ${APP_SRC}/presentation/style/colors.cpp
    ${APP_SRC}/core/preferences.h ${APP_SRC}/core/preferences.cpp ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp
    ${APP_SRC}/android/app/applocale.h ${APP_SRC}/android/app/applocale.cpp
    ${APP_SRC}/android/app/screenlock.h ${APP_SRC}/android/app/screenlock.cpp)
# The technical info's sections and the libraries' table (2026-12-23).
add_qt_test(appinfo ${APP_SRC}/presentation/ui/appinfo.h ${APP_SRC}/presentation/ui/appinfo.cpp
    ${APP_SRC}/presentation/ui/credits.h ${APP_SRC}/presentation/ui/credits.cpp
    ${APP_SRC}/presentation/ui/info.h ${APP_SRC}/presentation/ui/info.cpp
    ${APP_SRC}/presentation/ui/inforows.h
    ${APP_SRC}/core/appversion.h ${APP_SRC}/core/appversion.cpp
    ${APP_SRC}/core/deviceinfo.h ${APP_SRC}/core/deviceinfo.cpp)
# When the player lets go of a paused video and loads it back (PlayerRest).
add_qt_test(screenbrightness ${APP_SRC}/android/screen/screenbrightness.h ${APP_SRC}/android/screen/screenbrightness.cpp)
add_qt_test(pictureinpicture ${APP_SRC}/android/screen/pictureinpicture.h ${APP_SRC}/android/screen/pictureinpicture.cpp
    ${APP_SRC}/core/preferences.h ${APP_SRC}/core/preferences.cpp ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp
    ${APP_SRC}/android/app/applocale.h ${APP_SRC}/android/app/applocale.cpp
    ${APP_SRC}/android/app/screenlock.h ${APP_SRC}/android/app/screenlock.cpp)
add_qt_test(boostlimiter ${APP_SRC}/media/playback/boostlimiter.h ${APP_SRC}/media/playback/boostlimiter.cpp)
add_qt_test(playerrest ${APP_SRC}/media/playback/playerrest.h ${APP_SRC}/media/playback/playerrest.cpp)
add_qt_test(videoaspect ${APP_SRC}/media/playback/videoaspect.h ${APP_SRC}/media/playback/videoaspect.cpp
    ${APP_SRC}/media/playback/framepacing.h ${APP_SRC}/media/playback/framepacing.cpp
    ${APP_SRC}/core/preferences.h ${APP_SRC}/core/preferences.cpp ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp
    ${APP_SRC}/android/app/applocale.h ${APP_SRC}/android/app/applocale.cpp
    ${APP_SRC}/android/app/screenlock.h ${APP_SRC}/android/app/screenlock.cpp)
# Where a held thumbnail plays on from (2026-12-24).
add_qt_test(holdplaces ${APP_SRC}/media/thumbs/holdplaces.h)
add_qt_test(liftedframes ${APP_SRC}/media/thumbs/liftedframes.h ${APP_SRC}/media/thumbs/liftedframes.cpp)
add_qt_test(previewrub ${APP_SRC}/media/thumbs/previewrub.h ${APP_SRC}/media/thumbs/previewrub.cpp)
# The downloads' list, cancel and retry: yt-dlp is the host's own (QProcess)
# here, and the storage a temporary folder (stubs/filebrowser_stub.cpp).
add_qt_test(downloadmanager
    ${APP_SRC}/jobs/downloadmanager.h ${APP_SRC}/jobs/downloadmanager.cpp
    ${APP_SRC}/android/notify/latestcall.h ${APP_SRC}/android/notify/latestcall.cpp
    ${APP_SRC}/android/notify/progressnotification.h ${APP_SRC}/android/notify/progressnotification.cpp
    ${APP_SRC}/connection/web/ytdlp.h ${APP_SRC}/connection/web/ytdlp.cpp
    ${APP_SRC}/connection/web/ytdlpattempts.h ${APP_SRC}/connection/web/ytdlpattempts.cpp
    ${APP_SRC}/connection/link/linkanswer.h ${APP_SRC}/connection/link/linkanswer.cpp
    ${APP_SRC}/connection/link/listpages.h ${APP_SRC}/connection/link/listpages.cpp
    ${APP_SRC}/connection/link/linkname.h ${APP_SRC}/connection/link/linkname.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp
    ${APP_SRC}/core/statefile.h ${APP_SRC}/core/statefile.cpp
    ${APP_SRC}/android/notify/notifications.h ${APP_SRC}/android/notify/notifications.cpp
    ${APP_SRC}/core/threadpriority.h ${APP_SRC}/core/enumor.h
    stubs/filebrowser_stub.cpp
    ${APP_SRC}/connection/web/filefetch.h ${APP_SRC}/connection/web/filefetch.cpp
    ${APP_SRC}/connection/web/curlcerts.h ${APP_SRC}/connection/web/curlcerts.cpp
    ${APP_SRC}/storage/treepath.h ${APP_SRC}/storage/treepath.cpp
    ${APP_SRC}/storage/folderpicker.h ${APP_SRC}/storage/folderpicker.cpp
    ${APP_SRC}/media/thumbs/thumbservice.h stubs/thumbservice_stub.cpp
    ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp
    ${APP_SRC}/library/post/postimport.h ${APP_SRC}/library/post/postimport.cpp
    ${APP_SRC}/library/post/tagfile.h ${APP_SRC}/library/post/tagfile.cpp
    ${APP_SRC}/library/post/gifxmp.h ${APP_SRC}/library/post/gifxmp.cpp
    ${APP_SRC}/connection/gallery/gallerydl.h ${APP_SRC}/connection/gallery/gallerydl.cpp
    ${APP_SRC}/connection/gallery/boardlogins.h ${APP_SRC}/connection/gallery/boardlogins.cpp
    ${APP_SRC}/connection/gallery/tagapi.h ${APP_SRC}/connection/gallery/tagapi.cpp
    ${APP_SRC}/library/database/mediadb.h ${APP_SRC}/library/database/mediadb.cpp
    ${APP_SRC}/library/entryorder.h ${APP_SRC}/library/entryorder.cpp)
# Pictures come by libcurl, from a web server in the test (httpstub.h).
target_link_libraries(tst_downloadmanager PRIVATE CURL::libcurl Qt6::Network)
# rule34's API for the tags' types, from a web server in the test.
add_qt_test(tagapi ${APP_SRC}/connection/gallery/tagapi.h ${APP_SRC}/connection/gallery/tagapi.cpp
    ${APP_SRC}/connection/gallery/gallerydl.h
    ${APP_SRC}/connection/web/filefetch.h ${APP_SRC}/connection/web/filefetch.cpp
    ${APP_SRC}/connection/web/curlcerts.h ${APP_SRC}/connection/web/curlcerts.cpp
    ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp)
target_link_libraries(tst_tagapi PRIVATE CURL::libcurl Qt6::Network)
add_qt_test(enumor ${APP_SRC}/core/enumor.h)
add_qt_test(hdelegate)
# owl::serial: the app's files in MessagePack, atomic writes, <file>.bad.
add_qt_test(owlserial)
# The virtual memory's dump (/proc/self/smaps as MessagePack), and
# MemoryCare, which takes one off the GUI thread after each release.
add_qt_test(memorydump ${APP_SRC}/core/memorydump.h ${APP_SRC}/core/memorydump.cpp)
add_qt_test(memorycare ${APP_SRC}/presentation/ui/memorycare.h ${APP_SRC}/presentation/ui/memorycare.cpp
    ${APP_SRC}/core/memorydump.h ${APP_SRC}/core/memorydump.cpp)
# owl::external::qt::log: owl::log for Qt (templates, run-time level, no
# macros), its categories, the Qt types in a format, the bridge and the ring.
add_qt_test(owlqtlog)
# owl::async: the Worker (one thread, started by the first task), the Task
# that holds its capture inline, run() back to a QObject's thread, and the
# Errand, whose thread lasts as long as the call it serves.
add_qt_test(owlasync)
# The return to the front, which Qt says outside of any event, is work the
# watchdog sees (2026-12-23). QWindowSystemInterface plays Android's part.
find_package(Qt6 REQUIRED COMPONENTS GuiPrivate)
add_qt_test(owlfront)
target_link_libraries(tst_owlfront PRIVATE Qt6::GuiPrivate)
# owl::thread: sptr (a shared pointer any thread reads or swaps) and signal
# (an HTalk whose slots run on a chosen worker's thread).
add_qt_test(owlthread)
# The small settings (TileLayout, HomeFeed) written on owl::async's worker.
add_qt_test(settingswriter ${APP_SRC}/core/settingswriter.h ${APP_SRC}/core/settingswriter.cpp)
# The app's lists through owl::serial: <name>.bin, the old .json read once.
add_qt_test(statefile ${APP_SRC}/core/statefile.h ${APP_SRC}/core/statefile.cpp
    ${APP_SRC}/core/statecodec.h)
# owl::fileinfo only where a test reads files with it: it links FFmpeg
# statically, which every test (and Qt Multimedia's own FFmpeg) can do without.
add_qt_test(fileinfolibraries)
target_link_libraries(tst_fileinfolibraries PRIVATE owl::fileinfo)
add_qt_test(fileinfopresent)
target_link_libraries(tst_fileinfopresent PRIVATE owl::fileinfo)
add_qt_test(fileinfovideo)
target_link_libraries(tst_fileinfovideo PRIVATE owl::fileinfo)
add_qt_test(fileinfomodel)
target_link_libraries(tst_fileinfomodel PRIVATE owl::fileinfo)
# A picture's camera and place, by Exiv2, whose own pen writes the pictures.
add_qt_test(fileinfoimage)
target_link_libraries(tst_fileinfoimage PRIVATE owl::fileinfo Exiv2::exiv2lib)
add_qt_test(fileinfokind)
target_link_libraries(tst_fileinfokind PRIVATE owl::fileinfo)
# The one tag reader (owl::fileinfo::readTags()) against the app's real
# writeTags(): every format written, then read back the same.
add_qt_test(fileinfotags ${APP_SRC}/library/post/tagfile.h ${APP_SRC}/library/post/tagfile.cpp
    ${APP_SRC}/library/post/gifxmp.h ${APP_SRC}/library/post/gifxmp.cpp
    ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp)
target_link_libraries(tst_fileinfotags PRIVATE owl::fileinfo)
# A video's pictures made on the CPU, for the previews of what the hardware
# decoder doesn't take: the APK's own FFmpeg there, vcpkg's here (dav1d reads
# the AV1 of data/video/). Compiled here, not in app_under_test: only this
# test links FFmpeg's libraries.
# Found here again: cmake/owl.cmake finds it inside a function, which keeps
# the variables pkg_check_modules() reads.
find_package(PkgConfig REQUIRED)
pkg_check_modules(soft_libav REQUIRED IMPORTED_TARGET
    libavformat libavcodec libavutil libswscale)
add_qt_test(softframes)
target_sources(tst_softframes PRIVATE
    ${APP_SRC}/media/thumbs/softframes.h ${APP_SRC}/media/thumbs/softframes.cpp
    ${APP_SRC}/reduce/av.hpp ${APP_SRC}/reduce/av.cpp)
target_link_libraries(tst_softframes PRIVATE PkgConfig::soft_libav)
# The 1080p conversion's frames: scaled by several threads, and whole ones
# out of interlaced ones (2026-12-23).
pkg_check_modules(reduce_libav REQUIRED IMPORTED_TARGET
    libavfilter libavformat libavcodec libavutil libswscale)
add_qt_test(reduceframes)
target_sources(tst_reduceframes PRIVATE
    ${APP_SRC}/reduce/scale.hpp ${APP_SRC}/reduce/scale.cpp
    ${APP_SRC}/reduce/deinterlace.hpp ${APP_SRC}/reduce/deinterlace.cpp
    ${APP_SRC}/reduce/scenecut.hpp ${APP_SRC}/reduce/scenecut.cpp
    ${APP_SRC}/reduce/av.hpp ${APP_SRC}/reduce/av.cpp)
target_include_directories(tst_reduceframes PRIVATE ${APP_SRC}/reduce)
target_link_libraries(tst_reduceframes PRIVATE PkgConfig::reduce_libav)
# The info window's page: what the models show, worded (owl::media::info).
add_qt_test(infopage ${APP_SRC}/media/info/infopage.h
    ${APP_SRC}/media/info/infowriter.h ${APP_SRC}/media/info/infowriter.cpp
    ${APP_SRC}/presentation/ui/inforows.h
    ${APP_SRC}/presentation/ui/timetext.h ${APP_SRC}/presentation/ui/timetext.cpp)
target_link_libraries(tst_infopage PRIVATE owl::fileinfo)
# The reader is compiled here, not in app_under_test: it static_asserts the
# OWL_* macros, which only a target linking owl::fileinfo gets.
add_qt_test(inforeader)
target_sources(tst_inforeader PRIVATE ${APP_SRC}/media/info/inforeader.h
    ${APP_SRC}/media/info/inforeader.cpp
    ${APP_SRC}/library/search/searchquery.h ${APP_SRC}/library/search/searchquery.cpp
    # A post's tags written into the files it reads (tagfile.h).
    ${APP_SRC}/library/post/tagfile.h ${APP_SRC}/library/post/tagfile.cpp
    ${APP_SRC}/library/post/gifxmp.h ${APP_SRC}/library/post/gifxmp.cpp
    ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp)
target_link_libraries(tst_inforeader PRIVATE owl::fileinfo)
add_qt_test(timetext ${APP_SRC}/presentation/ui/timetext.h ${APP_SRC}/presentation/ui/timetext.cpp)
# A file's name as emoji, while names are hidden (2026-12-26).
add_qt_test(emojinames ${APP_SRC}/presentation/ui/emojinames.h ${APP_SRC}/presentation/ui/emojinames.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
add_qt_test(ytdlpattempts ${APP_SRC}/connection/web/ytdlpattempts.h ${APP_SRC}/connection/web/ytdlpattempts.cpp
    ${APP_SRC}/connection/link/linkname.h ${APP_SRC}/connection/link/linkname.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
# What yt-dlp prints of a page: a stream, an HD video's two files, a list.
add_qt_test(linkanswer ${APP_SRC}/connection/link/linkanswer.h ${APP_SRC}/connection/link/linkanswer.cpp
    ${APP_SRC}/connection/web/ytdlpattempts.h ${APP_SRC}/connection/web/ytdlpattempts.cpp
    ${APP_SRC}/connection/link/linkname.h ${APP_SRC}/connection/link/linkname.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
# The yt-dlp in the APK against the copy youtubedl-android unpacked for an
# older build (ytdlp::dropStaleBundle; 0.0.79).
add_qt_test(ytdlpbundle ${APP_SRC}/connection/web/ytdlp.h ${APP_SRC}/connection/web/ytdlp.cpp
    ${APP_SRC}/connection/web/ytdlpattempts.h ${APP_SRC}/connection/web/ytdlpattempts.cpp
    ${APP_SRC}/connection/link/linkname.h ${APP_SRC}/connection/link/linkname.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
add_qt_test(linkname ${APP_SRC}/connection/link/linkname.h ${APP_SRC}/connection/link/linkname.cpp)
add_qt_test(appaccess ${APP_SRC}/android/app/appaccess.h ${APP_SRC}/android/app/appaccess.cpp)
# libsounds.a, as in the app: its Opus file and libopus's decoding of it.
add_subdirectory(${APP_SRC}/presentation/sounds sounds)
add_qt_test(sounds)
target_link_libraries(tst_sounds PRIVATE sounds owl::owl)
target_compile_definitions(tst_sounds PRIVATE
    SOUNDS_SOURCE_DIR="${APP_SRC}/presentation/sounds")
# Android's Back through the places the app went (BackStack).
add_qt_test(backstack ${APP_SRC}/presentation/ui/backstack.h ${APP_SRC}/presentation/ui/backstack.cpp)
add_qt_test(linkkinds ${APP_SRC}/connection/link/linkkinds.h ${APP_SRC}/connection/link/linkkinds.cpp
    ${APP_SRC}/core/statefile.h ${APP_SRC}/core/statefile.cpp
    ${APP_SRC}/connection/link/linkname.h ${APP_SRC}/connection/link/linkname.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp
    ${APP_SRC}/connection/web/ytdlpattempts.h ${APP_SRC}/connection/web/ytdlpattempts.cpp)
add_qt_test(homestream ${APP_SRC}/library/home/homeitems.h ${APP_SRC}/library/home/homestream.h
    ${APP_SRC}/library/home/homestream.cpp ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
# The downloads' pictures through libcurl, against a web server in the test.
add_qt_test(filefetch ${APP_SRC}/connection/web/filefetch.h ${APP_SRC}/connection/web/filefetch.cpp
    ${APP_SRC}/connection/web/curlcerts.h ${APP_SRC}/connection/web/curlcerts.cpp)
target_link_libraries(tst_filefetch PRIVATE CURL::libcurl Qt6::Network)
# A video from the web, brought ahead while it plays (2026-12-24): its pieces,
# the thread that fetches them, when the play waits, and all of it on a real
# player. What includes Qt Multimedia or FFmpeg is compiled here, not in
# app_under_test.
find_package(Qt6 REQUIRED COMPONENTS Multimedia)
set(STREAM_SOURCES
    ${APP_SRC}/connection/web/byteranges.h ${APP_SRC}/connection/web/byteranges.cpp
    ${APP_SRC}/connection/web/streamfetch.h ${APP_SRC}/connection/web/streamfetch.cpp
    ${APP_SRC}/connection/web/mp4pair.h ${APP_SRC}/connection/web/mp4pair.cpp
    ${APP_SRC}/connection/web/streampair.h ${APP_SRC}/connection/web/streampair.cpp
    ${APP_SRC}/connection/web/curlcerts.h ${APP_SRC}/connection/web/curlcerts.cpp)
add_qt_test(byteranges ${APP_SRC}/connection/web/byteranges.h ${APP_SRC}/connection/web/byteranges.cpp)
add_qt_test(buffergate ${APP_SRC}/media/playback/buffergate.h ${APP_SRC}/media/playback/buffergate.cpp)
add_qt_test(streamfetch ${STREAM_SOURCES})
target_link_libraries(tst_streamfetch PRIVATE CURL::libcurl Qt6::Network)
# A video and its sound, two files, as one (YouTube in HD).
add_qt_test(mp4pair ${STREAM_SOURCES})
target_link_libraries(tst_mp4pair PRIVATE CURL::libcurl Qt6::Network)
add_qt_test(streambuffer)
target_sources(tst_streambuffer PRIVATE
    ${APP_SRC}/media/playback/streambuffer.h ${APP_SRC}/media/playback/streambuffer.cpp)
target_link_libraries(tst_streambuffer PRIVATE CURL::libcurl Qt6::Multimedia)
# The frame under a finger that seeks, of a file and of such a video.
add_qt_test(seekpreview ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp
    ${APP_SRC}/library/database/mediaentry.h ${APP_SRC}/library/database/mediaentry.cpp
    ${APP_SRC}/media/thumbs/thumbservice.h stubs/thumbservice_stub.cpp)
target_sources(tst_seekpreview PRIVATE
    ${APP_SRC}/media/playback/streambuffer.h ${APP_SRC}/media/playback/streambuffer.cpp
    ${APP_SRC}/media/thumbs/seekpreview.h ${APP_SRC}/media/thumbs/seekpreview.cpp
    ${APP_SRC}/media/thumbs/framegrabber.h ${APP_SRC}/media/thumbs/framegrabber.cpp
    ${APP_SRC}/media/thumbs/softframes.h ${APP_SRC}/media/thumbs/softframes.cpp
    ${APP_SRC}/reduce/av.hpp ${APP_SRC}/reduce/av.cpp)
target_compile_definitions(tst_seekpreview PRIVATE OWL_SOFT_FRAMES)
target_link_libraries(tst_seekpreview PRIVATE CURL::libcurl Qt6::Multimedia
    PkgConfig::soft_libav)
# A song in a video's clothes: the picture that never changes, by its packets'
# sizes, and read off a file and a link.
add_qt_test(stillness ${APP_SRC}/media/formats/stillness.h)
add_qt_test(stillpicture)
target_sources(tst_stillpicture PRIVATE
    ${APP_SRC}/media/playback/stillpicture.h ${APP_SRC}/media/playback/stillpicture.cpp
    ${APP_SRC}/media/thumbs/sidereader.h
    ${APP_SRC}/media/thumbs/softframes.h ${APP_SRC}/media/thumbs/softframes.cpp
    ${APP_SRC}/reduce/av.hpp ${APP_SRC}/reduce/av.cpp)
target_compile_definitions(tst_stillpicture PRIVATE OWL_SOFT_FRAMES)
target_link_libraries(tst_stillpicture PRIVATE CURL::libcurl Qt6::Network
    PkgConfig::soft_libav)
# The downloads' folders, from the tree URI Android's folder picker gives.
add_qt_test(treepath ${APP_SRC}/storage/treepath.h ${APP_SRC}/storage/treepath.cpp)
# owl-stl's image viewer (owl::qt-image, the user, 2026-12-15: "coloca ele
# na STL e só chama pelo código do app"): its tests live here, like all of
# owl's.
add_qt_test(tilegrid)
target_link_libraries(tst_tilegrid PRIVATE owl::qt-image)
add_qt_test(tiledecoder)
target_link_libraries(tst_tiledecoder PRIVATE owl::qt-image)
# owl::image: the decoders over each format's library, no Qt.
add_qt_test(owlimage)
target_link_libraries(tst_owlimage PRIVATE owl::image)
# owl::texture: the thumbnails as KTX2 (UASTC, RDO, zstd) and their GPU levels.
add_qt_test(owltexture)
target_link_libraries(tst_owltexture PRIVATE owl::texture)
# The ASTC 4x4 encoder on the GPU (GpuAstc, 2026-12-20: "usar as threads da
# gpu com o opengl para o transcode"): Mesa's surfaceless EGL, its blocks
# checked against libktx's astcenc decode.
add_qt_test(gpuastc ${APP_SRC}/media/thumbs/gpuastc.h
    ${APP_SRC}/media/thumbs/gpuastc.cpp)
qt_add_resources(tst_gpuastc "shaders"
    PREFIX "/shaders"
    BASE "${APP_SRC}/media/thumbs"
    FILES "${APP_SRC}/media/thumbs/astc4x4.comp.gles"
        "${APP_SRC}/media/thumbs/halve.comp.gles")
# A long picture read in blocks of 256 rows, top to bottom in one pass
# (StripReader, 2026-12-20: "faz um leitor em c++ que constroi em blocos de
# 256").
add_qt_test(stripreader ${APP_SRC}/media/images/stripreader.h
    ${APP_SRC}/media/images/stripreader.cpp)
add_qt_test(masonrylayout ${APP_SRC}/library/reorderable.h ${APP_SRC}/presentation/ui/masonrylayout.h ${APP_SRC}/presentation/ui/masonrylayout.cpp
    ${APP_SRC}/library/home/homeitems.h ${APP_SRC}/library/home/homestream.h ${APP_SRC}/library/home/homestream.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
# The icon of a file with no picture, by its type (2026-12-23).
add_qt_test(fileicons
    ${APP_SRC}/media/formats/fileicons.h ${APP_SRC}/media/formats/fileicons.cpp ${APP_SRC}/media/formats/rawformats.h
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
# A folder's icon, by its name (2026-12-23).
add_qt_test(foldericons
    ${APP_SRC}/media/formats/foldericons.h ${APP_SRC}/media/formats/foldericons.cpp)
add_qt_test(mediakind ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
add_qt_test(preferences ${APP_SRC}/core/preferences.h ${APP_SRC}/core/preferences.cpp ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp
    ${APP_SRC}/android/app/applocale.h ${APP_SRC}/android/app/applocale.cpp
    ${APP_SRC}/android/app/screenlock.h ${APP_SRC}/android/app/screenlock.cpp)
# The palette, dark and light (2026-11-23).
add_qt_test(colors ${APP_SRC}/presentation/style/colors.h ${APP_SRC}/presentation/style/colors.cpp
    ${APP_SRC}/core/preferences.h ${APP_SRC}/core/preferences.cpp ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp
    ${APP_SRC}/android/app/applocale.h ${APP_SRC}/android/app/applocale.cpp
    ${APP_SRC}/android/app/screenlock.h ${APP_SRC}/android/app/screenlock.cpp)
# The icons' SVGs in a theme's colours (2026-12-23).
add_qt_test(icons ${APP_SRC}/presentation/style/icons.h ${APP_SRC}/presentation/style/icons.cpp
    ${APP_SRC}/presentation/style/colors.h ${APP_SRC}/presentation/style/colors.cpp
    ${APP_SRC}/core/preferences.h ${APP_SRC}/core/preferences.cpp ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp
    ${APP_SRC}/android/app/applocale.h ${APP_SRC}/android/app/applocale.cpp
    ${APP_SRC}/android/app/screenlock.h ${APP_SRC}/android/app/screenlock.cpp)
# What the app draws, as one tree of classes down to Draw (2026-11-23).
add_qt_test(draw ${APP_SRC}/presentation/style/draw.h ${APP_SRC}/presentation/style/draw.cpp
    ${APP_SRC}/presentation/style/drawwindows.h ${APP_SRC}/presentation/style/drawwindows.cpp
        ${APP_SRC}/presentation/style/lamp.h ${APP_SRC}/presentation/style/lamp.cpp
        ${APP_SRC}/presentation/style/render.h ${APP_SRC}/presentation/style/render.cpp ${APP_SRC}/presentation/style/staticvalues.h
    ${APP_SRC}/presentation/style/colors.h ${APP_SRC}/presentation/style/colors.cpp
    ${APP_SRC}/core/preferences.h ${APP_SRC}/core/preferences.cpp ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp
    ${APP_SRC}/android/app/applocale.h ${APP_SRC}/android/app/applocale.cpp
    ${APP_SRC}/android/app/screenlock.h ${APP_SRC}/android/app/screenlock.cpp)
# Every text's look, as kinds of Draw read from TextValues' constexpr
# tables, the dark one and its light version (2026-11-29).
add_qt_test(drawtext ${APP_SRC}/presentation/style/draw.h ${APP_SRC}/presentation/style/draw.cpp
    ${APP_SRC}/presentation/style/drawtext.h ${APP_SRC}/presentation/style/drawtext.cpp ${APP_SRC}/presentation/style/textvalues.h
    ${APP_SRC}/presentation/style/lamp.h ${APP_SRC}/presentation/style/lamp.cpp
    ${APP_SRC}/presentation/style/render.h ${APP_SRC}/presentation/style/render.cpp ${APP_SRC}/presentation/style/staticvalues.h
    ${APP_SRC}/presentation/style/colors.h ${APP_SRC}/presentation/style/colors.cpp
    ${APP_SRC}/core/preferences.h ${APP_SRC}/core/preferences.cpp ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp
    ${APP_SRC}/android/app/applocale.h ${APP_SRC}/android/app/applocale.cpp
    ${APP_SRC}/android/app/screenlock.h ${APP_SRC}/android/app/screenlock.cpp)
# Every tab bar's state, the settings' sections first (2026-11-24).
add_qt_test(headerrow ${APP_SRC}/presentation/ui/headerrow.h ${APP_SRC}/presentation/ui/headerrow.cpp)
# The demo's cube and its confetti, with no GPU (2026-12-25).
add_qt_test(cubeworld ${APP_SRC}/presentation/demo/cubeworld.h ${APP_SRC}/presentation/demo/cubeworld.cpp)
# The light of a place from its HDRI (2026-12-25).
add_qt_test(environment ${APP_SRC}/presentation/demo/environment.h ${APP_SRC}/presentation/demo/environment.cpp)
target_compile_definitions(tst_environment PRIVATE
    DEMO_TEXTURES="${APP_SRC}/presentation/demo/textures")
add_qt_test(tabs ${APP_SRC}/presentation/ui/tabs.h ${APP_SRC}/presentation/ui/tabs.cpp)
# Closing the app (the bridge notification's Close): off Android it quits
# the event loop, as main()'s app.exec() sees it.
add_qt_test(appexit ${APP_SRC}/android/app/appexit.h ${APP_SRC}/android/app/appexit.cpp)
add_qt_test(animations ${APP_SRC}/presentation/style/animations.h ${APP_SRC}/presentation/style/animations.cpp)
# Image Board Helper's server: the transport with the real protocol
# (src/ts/dist/bridge.mjs in Qt's V4), over a fake app, through real sockets.
# The protocol's own cases are src/ts's (npm test).
add_qt_test(scriptbridge
    ${APP_SRC}/connection/bridge/bridgeserver.h ${APP_SRC}/connection/bridge/bridgeserver.cpp
    ${APP_SRC}/connection/bridge/bridgehost.h ${APP_SRC}/connection/bridge/bridgehost.cpp
    ${APP_SRC}/connection/bridge/protocolapp.h ${APP_SRC}/connection/bridge/protocolapp.cpp
    ${APP_SRC}/connection/bridge/appline.h ${APP_SRC}/connection/bridge/appline.cpp
    ${APP_SRC}/connection/bridge/bridgeapp.h ${APP_SRC}/connection/bridge/bridgeapp.cpp
    ${APP_SRC}/connection/bridge/systemreports.h ${APP_SRC}/connection/bridge/systemreports.cpp
    ${APP_SRC}/android/app/appexit.h ${APP_SRC}/android/app/appexit.cpp
    ${APP_SRC}/android/app/bridgetile.h ${APP_SRC}/android/app/bridgetile.cpp
    ${APP_SRC}/core/preferences.h ${APP_SRC}/core/preferences.cpp ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp
    ${APP_SRC}/android/notify/notifications.h ${APP_SRC}/android/notify/notifications.cpp)
# The protocol at the app's own resource path (the root CMakeLists.txt).
qt_add_resources(tst_scriptbridge "bridge_protocol"
    PREFIX "/ts"
    BASE "${APP_SRC}/ts/dist"
    FILES "${APP_SRC}/ts/dist/bridge.mjs" "${APP_SRC}/ts/dist/debug.mjs")
# The debug bridge on the debug app's server: the override, /debug/* through
# the real protocol in V4 (debug.mjs beside bridge.mjs), over a fake part.
add_qt_test(debugbridge
    ${APP_SRC}/connection/bridge/bridgeserver.h ${APP_SRC}/connection/bridge/bridgeserver.cpp
    ${APP_SRC}/connection/bridge/bridgehost.h ${APP_SRC}/connection/bridge/bridgehost.cpp
    ${APP_SRC}/connection/bridge/protocolapp.h ${APP_SRC}/connection/bridge/protocolapp.cpp
    ${APP_SRC}/connection/bridge/appline.h ${APP_SRC}/connection/bridge/appline.cpp
    ${APP_SRC}/connection/bridge/bridgeapp.h ${APP_SRC}/connection/bridge/bridgeapp.cpp
    ${APP_SRC}/connection/bridge/systemreports.h ${APP_SRC}/connection/bridge/systemreports.cpp
    ${APP_SRC}/android/app/appexit.h ${APP_SRC}/android/app/appexit.cpp
    ${APP_SRC}/android/app/bridgetile.h ${APP_SRC}/android/app/bridgetile.cpp
    ${APP_SRC}/core/preferences.h ${APP_SRC}/core/preferences.cpp ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp
    ${APP_SRC}/android/notify/notifications.h ${APP_SRC}/android/notify/notifications.cpp)
qt_add_resources(tst_debugbridge "debug_protocol"
    PREFIX "/ts"
    BASE "${APP_SRC}/ts/dist"
    FILES "${APP_SRC}/ts/dist/bridge.mjs" "${APP_SRC}/ts/dist/debug.mjs")
add_qt_test(foldermedia
    ${APP_SRC}/storage/foldermedia.h ${APP_SRC}/storage/foldermedia.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
add_qt_test(imageinfo ${PLAYLIST_SOURCES} ${APP_SRC}/presentation/ui/inforows.h
    ${APP_SRC}/media/playback/imageinfo.h ${APP_SRC}/media/playback/imageinfo.cpp)
add_qt_test(playlistmodel ${PLAYLIST_SOURCES})
# What the player warms up around the entry on show (the swipe's next and
# previous picture or cover).
add_qt_test(stagestrip ${PLAYLIST_SOURCES}
    ${APP_SRC}/media/playback/longpicture.h
    ${APP_SRC}/media/playback/stagestrip.h ${APP_SRC}/media/playback/stagestrip.cpp)
add_qt_test(neighbours ${PLAYLIST_SOURCES}
    ${APP_SRC}/media/playback/neighbours.h ${APP_SRC}/media/playback/neighbours.cpp)
# A video's thumbnail over the frame until its first frame.
add_qt_test(videocover ${APP_SRC}/media/playback/videocover.h ${APP_SRC}/media/playback/videocover.cpp)
add_qt_test(mediaentry ${PLAYLIST_SOURCES})
add_qt_test(historylist ${PLAYLIST_SOURCES} ${APP_SRC}/library/seendata.h
    ${APP_SRC}/library/historylist.h ${APP_SRC}/library/historylist.cpp)
add_qt_test(onlinelist ${PLAYLIST_SOURCES} ${APP_SRC}/library/seendata.h
    ${APP_SRC}/library/onlinelist.h ${APP_SRC}/library/onlinelist.cpp)
add_qt_test(snapshotqueue ${PLAYLIST_SOURCES} ${APP_SRC}/library/seendata.h
    ${APP_SRC}/library/historylist.h ${APP_SRC}/library/historylist.cpp
    ${APP_SRC}/library/playlist/snapshotqueue.h ${APP_SRC}/library/playlist/snapshotqueue.cpp)
add_qt_test(seedlists ${PLAYLIST_SOURCES} ${APP_SRC}/library/seendata.h
    ${APP_SRC}/library/historylist.h ${APP_SRC}/library/historylist.cpp
    ${APP_SRC}/library/seedlists.h ${APP_SRC}/library/seedlists.cpp)
add_qt_test(m3ufile ${PLAYLIST_SOURCES} ${APP_SRC}/library/playlist/m3ufile.h
    ${APP_SRC}/library/playlist/m3ufile.cpp)
add_qt_test(playlistsearch ${PLAYLIST_SOURCES}
    ${APP_SRC}/library/playlist/playlistsearch.h ${APP_SRC}/library/playlist/playlistsearch.cpp
    ${APP_SRC}/library/search/tagscope.h ${APP_SRC}/library/search/tagscope.cpp
    ${APP_SRC}/library/search/searchscore.h ${APP_SRC}/library/search/searchscore.cpp
    ${APP_SRC}/library/search/searchquery.h ${APP_SRC}/library/search/searchquery.cpp)
add_qt_test(viewtops ${APP_SRC}/storage/viewtops.h ${APP_SRC}/storage/viewtops.cpp
    ${APP_SRC}/core/statefile.h ${APP_SRC}/core/statefile.cpp)
set(TILE_LAYOUT_SOURCES
    ${APP_SRC}/presentation/ui/tilelayout.h ${APP_SRC}/presentation/ui/tilelayout.cpp
    ${APP_SRC}/presentation/ui/viewmodes.h ${APP_SRC}/presentation/ui/viewmodes.cpp
    ${APP_SRC}/presentation/ui/tileviewmodes.h ${APP_SRC}/presentation/ui/tileviewmodes.cpp
    ${APP_SRC}/core/settingswriter.h ${APP_SRC}/core/settingswriter.cpp
    ${APP_SRC}/presentation/ui/justify.h ${APP_SRC}/presentation/ui/justify.cpp)
add_qt_test(viewmodes ${TILE_LAYOUT_SOURCES})
add_qt_test(tilelayout
    ${APP_SRC}/presentation/ui/tilelayout.h ${APP_SRC}/presentation/ui/tilelayout.cpp
    ${APP_SRC}/core/settingswriter.h ${APP_SRC}/core/settingswriter.cpp
    ${APP_SRC}/presentation/ui/justify.h ${APP_SRC}/presentation/ui/justify.cpp)
set(LIBRARY_SOURCES ${PLAYLIST_SOURCES}
    ${APP_SRC}/library/playlist/playlistdata.h
    ${APP_SRC}/library/playlist/playlistlibrary.h ${APP_SRC}/library/playlist/playlistlibrary.cpp)
add_qt_test(playlistlibrary ${LIBRARY_SOURCES})
add_qt_test(positionbook ${LIBRARY_SOURCES}
    ${APP_SRC}/library/home/positionbook.h ${APP_SRC}/library/home/positionbook.cpp)
add_qt_test(medialists ${LIBRARY_SOURCES} ${APP_SRC}/library/seendata.h
    ${APP_SRC}/library/home/positionbook.h ${APP_SRC}/library/home/positionbook.cpp
    ${APP_SRC}/library/historylist.h ${APP_SRC}/library/historylist.cpp
    ${APP_SRC}/library/onlinelist.h ${APP_SRC}/library/onlinelist.cpp
    ${APP_SRC}/library/playlist/snapshotqueue.h ${APP_SRC}/library/playlist/snapshotqueue.cpp
    ${APP_SRC}/library/seedlists.h ${APP_SRC}/library/seedlists.cpp
    ${APP_SRC}/library/database/devicelist.h ${APP_SRC}/library/database/devicelist.cpp
    ${APP_SRC}/library/database/mediaindex.h ${APP_SRC}/library/database/mediaindex.cpp
    ${APP_SRC}/library/medialists.h ${APP_SRC}/library/medialists.cpp)
add_qt_test(devicelist ${PLAYLIST_SOURCES}
    ${APP_SRC}/library/database/mediaindex.h ${APP_SRC}/library/database/mediaindex.cpp
    ${APP_SRC}/library/database/devicelist.h ${APP_SRC}/library/database/devicelist.cpp)
add_qt_test(mediaindex
    ${APP_SRC}/library/database/mediaindex.h ${APP_SRC}/library/database/mediaindex.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp
    ${APP_SRC}/library/database/mediadb.h ${APP_SRC}/library/database/mediadb.cpp
    ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp
    ${APP_SRC}/library/entryorder.h ${APP_SRC}/library/entryorder.cpp
    ${APP_SRC}/library/post/tagfile.h ${APP_SRC}/library/post/tagfile.cpp
    ${APP_SRC}/library/post/gifxmp.h ${APP_SRC}/library/post/gifxmp.cpp)
# The tags inside the files (readFileTags(), the one reader): compiled here,
# not in app_under_test, as the reader links owl::fileinfo and FFmpeg.
target_sources(tst_mediaindex PRIVATE ${APP_SRC}/library/database/filetags.h
    ${APP_SRC}/library/database/filetags.cpp)
target_link_libraries(tst_mediaindex PRIVATE owl::fileinfo)
# The tag scan's walk: every depth, no hidden folders, no links (2026-12-14).
add_qt_test(tagwalk
    ${APP_SRC}/jobs/tagwalk.h ${APP_SRC}/jobs/tagwalk.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
# The tag scan (2026-12-14): a folder every level down, the tags inside the
# files first, without rule34's key no request; the storage a temporary
# folder (stubs/filebrowser_stub.cpp).
add_qt_test(tagscan
    ${APP_SRC}/jobs/tagscan.h ${APP_SRC}/jobs/tagscan.cpp
    # "Redo all" asks the index for a walk into the new database.
    ${APP_SRC}/library/database/mediaindex.h ${APP_SRC}/library/database/mediaindex.cpp
    ${APP_SRC}/library/post/postname.h ${APP_SRC}/library/post/postname.cpp
    ${APP_SRC}/connection/gallery/boardlogins.h ${APP_SRC}/connection/gallery/boardlogins.cpp
    ${APP_SRC}/connection/gallery/tagapi.h ${APP_SRC}/connection/gallery/tagapi.cpp
    ${APP_SRC}/storage/treepath.h ${APP_SRC}/storage/treepath.cpp
    ${APP_SRC}/storage/folderpicker.h ${APP_SRC}/storage/folderpicker.cpp
    stubs/filebrowser_stub.cpp)
target_link_libraries(tst_tagscan PRIVATE CURL::libcurl Qt6::Network)
# The app's database: the files' facts, the tags' tables.
# A query's row as a struct: SQLite answers, reflect-cpp builds it.
add_qt_test(sqlrow ${APP_SRC}/library/database/sqlrow.h)
# The tags window's list and the tags' cache (tags.bin).
set(TAG_CACHE_SOURCES
    ${APP_SRC}/core/qtreflect.h
    ${APP_SRC}/library/database/tagentry.h
    ${APP_SRC}/library/database/tagcache.h ${APP_SRC}/library/database/tagcache.cpp
    ${APP_SRC}/library/database/mediadb.h ${APP_SRC}/library/database/mediadb.cpp
    ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp
    ${APP_SRC}/library/entryorder.h ${APP_SRC}/library/entryorder.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp
    ${APP_SRC}/library/search/searchquery.h ${APP_SRC}/library/search/searchquery.cpp)
add_qt_test(tagcache ${TAG_CACHE_SOURCES})
add_qt_test(tagbrowser ${TAG_CACHE_SOURCES}
    ${APP_SRC}/library/search/tagbrowser.h ${APP_SRC}/library/search/tagbrowser.cpp
    ${APP_SRC}/core/statefile.h ${APP_SRC}/core/statefile.cpp)
target_link_libraries(tst_sqlrow PRIVATE unofficial::sqlite3::sqlite3 reflectcpp::reflectcpp)
add_qt_test(mediadb ${APP_SRC}/library/database/mediadb.h ${APP_SRC}/library/database/mediadb.cpp
    ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp
    ${APP_SRC}/library/entryorder.h ${APP_SRC}/library/entryorder.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
# What the server's /v1/known answers: the posts MediaDb keeps, copied off
# the GUI thread, and each download's status.
add_qt_test(knownposts ${APP_SRC}/connection/bridge/knownposts.h ${APP_SRC}/connection/bridge/knownposts.cpp
    ${APP_SRC}/library/database/mediadb.h ${APP_SRC}/library/database/mediadb.cpp
    ${APP_SRC}/library/post/posttags.h ${APP_SRC}/library/post/posttags.cpp
    ${APP_SRC}/library/entryorder.h ${APP_SRC}/library/entryorder.cpp
    ${APP_SRC}/media/formats/mediakind.h ${APP_SRC}/media/formats/mediakind.cpp)
add_qt_test(homefeed ${LIBRARY_SOURCES} ${APP_SRC}/library/seendata.h
    ${APP_SRC}/library/home/positionbook.h ${APP_SRC}/library/home/positionbook.cpp
    ${APP_SRC}/library/historylist.h ${APP_SRC}/library/historylist.cpp
    ${APP_SRC}/library/onlinelist.h ${APP_SRC}/library/onlinelist.cpp
    ${APP_SRC}/library/playlist/snapshotqueue.h ${APP_SRC}/library/playlist/snapshotqueue.cpp
    ${APP_SRC}/library/seedlists.h ${APP_SRC}/library/seedlists.cpp
    ${APP_SRC}/library/medialists.h ${APP_SRC}/library/medialists.cpp
    ${APP_SRC}/library/database/devicelist.h ${APP_SRC}/library/database/devicelist.cpp
    ${APP_SRC}/library/database/mediaindex.h ${APP_SRC}/library/database/mediaindex.cpp
    ${APP_SRC}/library/home/homefeed.h ${APP_SRC}/library/home/homefeed.cpp
    ${APP_SRC}/library/home/homeviewmodes.h ${APP_SRC}/library/home/homeviewmodes.cpp
    ${APP_SRC}/library/home/homeitems.h ${APP_SRC}/library/home/homestream.h ${APP_SRC}/library/home/homestream.cpp
    ${APP_SRC}/library/search/searchquery.h ${APP_SRC}/library/search/searchquery.cpp
    ${APP_SRC}/library/search/searchscore.h ${APP_SRC}/library/search/searchscore.cpp
    ${APP_SRC}/library/search/searchservice.h ${APP_SRC}/library/search/searchservice.cpp
    ${APP_SRC}/presentation/ui/timetext.h ${APP_SRC}/presentation/ui/timetext.cpp
    ${APP_SRC}/core/enumor.h
    ${APP_SRC}/presentation/ui/tilelayout.h ${APP_SRC}/presentation/ui/tilelayout.cpp
    ${APP_SRC}/core/settingswriter.h ${APP_SRC}/core/settingswriter.cpp
    ${APP_SRC}/presentation/ui/justify.h ${APP_SRC}/presentation/ui/justify.cpp)

# The library add_qt_test() gathered, each source once.
get_property(app_under_test_sources GLOBAL PROPERTY APP_UNDER_TEST_SOURCES)
list(REMOVE_DUPLICATES app_under_test_sources)
add_library(app_under_test STATIC ${app_under_test_sources})
target_include_directories(app_under_test PUBLIC ${OWL_SOURCE_DIRS}
    ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(app_under_test PUBLIC
    Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick reflectcpp::reflectcpp
    unofficial::sqlite3::sqlite3 TagLib::tag Exiv2::exiv2lib cpuid::cpuid owl::owl
    owl::serial owl::qt-core owl::qt-log owl::qt-async owl::texture owl::image owl::gl
    owl::glesk)

# The screen tests (tst_ui_*, the user's rule of 2026-11-15: every addition is
# also tested by tapping and dragging): the app's own QML modules, built here
# with the same URIs, and its C++ types as the io.qt.filenameprovider module,
# so the QML under test runs on the real models. Stubs only where Android or
# the hardware would come in (ThumbService). QML compiled to bytecode only, as
# the app's default build.
set(QT_QML_GENERATE_QMLLS_INI OFF)
add_subdirectory(../qml/config app/Config)
add_subdirectory(../qml/controls app/MediaControls)
add_subdirectory(../qml/ui app/Ui)
set_target_properties(Config MediaControls Ui PROPERTIES
    QT_QMLCACHEGEN_ARGUMENTS --only-bytecode)

qt_add_library(AppTypes STATIC)
qt_add_qml_module(AppTypes
    URI "io.qt.filenameprovider"
    OUTPUT_DIRECTORY app/io/qt/filenameprovider
    SOURCES
        ${LIBRARY_SOURCES} ${APP_SRC}/library/seendata.h
        # The folders' icons, and the files' (Images.fileIcon).
        ${APP_SRC}/media/formats/foldericons.h ${APP_SRC}/media/formats/foldericons.cpp
        ${APP_SRC}/media/formats/fileicons.h ${APP_SRC}/media/formats/fileicons.cpp ${APP_SRC}/media/formats/rawformats.h
        ${APP_SRC}/library/home/positionbook.h ${APP_SRC}/library/home/positionbook.cpp
        ${APP_SRC}/library/historylist.h ${APP_SRC}/library/historylist.cpp
        ${APP_SRC}/presentation/ui/backstack.h ${APP_SRC}/presentation/ui/backstack.cpp
        # The settings' Permissions rows (tst_ui_accesssettings).
        ${APP_SRC}/android/app/appaccess.h ${APP_SRC}/android/app/appaccess.cpp
        ${APP_SRC}/presentation/ui/uisounds.h ${APP_SRC}/presentation/ui/uisounds.cpp
        ${APP_SRC}/library/onlinelist.h ${APP_SRC}/library/onlinelist.cpp
        ${APP_SRC}/library/playlist/snapshotqueue.h ${APP_SRC}/library/playlist/snapshotqueue.cpp
        # The player's Preloader (tst_ui_preload): what it warms up.
        ${APP_SRC}/media/playback/stagestrip.h ${APP_SRC}/media/playback/stagestrip.cpp
        ${APP_SRC}/media/playback/neighbours.h ${APP_SRC}/media/playback/neighbours.cpp
        ${APP_SRC}/library/seedlists.h ${APP_SRC}/library/seedlists.cpp
        # The home screen's (tst_ui_hometitles): the feed and its tiles.
        ${APP_SRC}/library/home/homefeed.h ${APP_SRC}/library/home/homefeed.cpp
        ${APP_SRC}/library/home/homeviewmodes.h ${APP_SRC}/library/home/homeviewmodes.cpp
        # Its search (the database's, away from the GUI thread).
        ${APP_SRC}/library/search/searchquery.h ${APP_SRC}/library/search/searchquery.cpp
        ${APP_SRC}/library/search/searchscore.h ${APP_SRC}/library/search/searchscore.cpp
        ${APP_SRC}/library/search/searchservice.h ${APP_SRC}/library/search/searchservice.cpp
        ${APP_SRC}/library/search/tagscope.h ${APP_SRC}/library/search/tagscope.cpp
        # The search bars' tag suggestions (tst_ui_homesearch,
        # tst_ui_playlistsearch).
        ${APP_SRC}/library/search/tagsuggestions.h ${APP_SRC}/library/search/tagsuggestions.cpp
        # The Home's recent and favourite searches (tst_ui_homesearch).
        ${APP_SRC}/library/search/savedsearches.h ${APP_SRC}/library/search/savedsearches.cpp
        ${APP_SRC}/library/home/homeitems.h
        ${APP_SRC}/library/home/homestream.h ${APP_SRC}/library/home/homestream.cpp
        ${APP_SRC}/presentation/ui/masonrylayout.h ${APP_SRC}/presentation/ui/masonrylayout.cpp
        # The home rail's swipe (tst_ui_homerail).
        ${APP_SRC}/presentation/ui/hittest.h ${APP_SRC}/presentation/ui/hittest.cpp
        # Every window's look (GlassSurface reads a DrawWindows), and the
        # palette Config forwards to.
        ${APP_SRC}/presentation/style/colors.h ${APP_SRC}/presentation/style/colors.cpp
        # The icons in the theme's colours (Config.paintIcon).
        ${APP_SRC}/presentation/style/icons.h ${APP_SRC}/presentation/style/icons.cpp
        ${APP_SRC}/presentation/style/draw.h ${APP_SRC}/presentation/style/draw.cpp
        ${APP_SRC}/presentation/style/drawwindows.h ${APP_SRC}/presentation/style/drawwindows.cpp
        # Every text's look (DrawnText reads a DrawText kind).
        ${APP_SRC}/presentation/style/drawtext.h ${APP_SRC}/presentation/style/drawtext.cpp ${APP_SRC}/presentation/style/textvalues.h
        ${APP_SRC}/presentation/style/lamp.h ${APP_SRC}/presentation/style/lamp.cpp
        ${APP_SRC}/presentation/style/render.h ${APP_SRC}/presentation/style/render.cpp ${APP_SRC}/presentation/style/staticvalues.h
        # Every tab bar's state (SettingsPanel's SettingsTabs).
        ${APP_SRC}/presentation/ui/headerrow.h ${APP_SRC}/presentation/ui/headerrow.cpp
        ${APP_SRC}/android/screen/camerahole.h ${APP_SRC}/android/screen/camerahole.cpp
        ${APP_SRC}/presentation/ui/tabs.h ${APP_SRC}/presentation/ui/tabs.cpp
        ${APP_SRC}/presentation/ui/credits.h ${APP_SRC}/presentation/ui/credits.cpp
        # The technical info, with the app's version.
        ${APP_SRC}/presentation/ui/appinfo.h ${APP_SRC}/presentation/ui/appinfo.cpp
        ${APP_SRC}/core/appversion.h ${APP_SRC}/core/appversion.cpp
        # Every movement's timing (the drawers, the bars, the tabs…).
        ${APP_SRC}/presentation/style/animations.h ${APP_SRC}/presentation/style/animations.cpp
        ${APP_SRC}/library/medialists.h ${APP_SRC}/library/medialists.cpp
        ${APP_SRC}/library/database/devicelist.h ${APP_SRC}/library/database/devicelist.cpp
        ${APP_SRC}/library/database/mediaindex.h ${APP_SRC}/library/database/mediaindex.cpp
        ${APP_SRC}/library/playlist/playlistsearch.h ${APP_SRC}/library/playlist/playlistsearch.cpp
        ${APP_SRC}/presentation/ui/tilelayout.h ${APP_SRC}/presentation/ui/tilelayout.cpp
        ${APP_SRC}/presentation/ui/viewmodes.h ${APP_SRC}/presentation/ui/viewmodes.cpp
        ${APP_SRC}/presentation/ui/tileviewmodes.h ${APP_SRC}/presentation/ui/tileviewmodes.cpp
        ${APP_SRC}/core/settingswriter.h ${APP_SRC}/core/settingswriter.cpp
        ${APP_SRC}/presentation/ui/justify.h ${APP_SRC}/presentation/ui/justify.cpp
        ${APP_SRC}/presentation/ui/timetext.h ${APP_SRC}/presentation/ui/timetext.cpp
        ${APP_SRC}/presentation/ui/emojinames.h ${APP_SRC}/presentation/ui/emojinames.cpp
        ${APP_SRC}/core/preferences.h ${APP_SRC}/core/preferences.cpp ${APP_SRC}/core/localaddress.h ${APP_SRC}/core/localaddress.cpp
        ${APP_SRC}/android/app/applocale.h ${APP_SRC}/android/app/applocale.cpp
    ${APP_SRC}/android/app/screenlock.h ${APP_SRC}/android/app/screenlock.cpp
        ${APP_SRC}/core/enumor.h
        # The drawer's (tst_ui_drawer): the light ones as they are, stubs
        # where Android or the hardware would come in.
        ${APP_SRC}/android/screen/haptics.h ${APP_SRC}/android/screen/haptics.cpp
        ${APP_SRC}/presentation/ui/keyboard.h ${APP_SRC}/presentation/ui/keyboard.cpp
        ${APP_SRC}/presentation/ui/clipboard.h ${APP_SRC}/presentation/ui/clipboard.cpp
        ${APP_SRC}/presentation/ui/inforows.h
        ${APP_SRC}/presentation/ui/memorycare.h ${APP_SRC}/presentation/ui/memorycare.cpp
        ${APP_SRC}/core/memorydump.h ${APP_SRC}/core/memorydump.cpp
        ${APP_SRC}/media/thumbs/previewrub.h ${APP_SRC}/media/thumbs/previewrub.cpp
        stubs/fileactions_stub.h stubs/fileactions_stub.cpp
        ${APP_SRC}/storage/selection.h ${APP_SRC}/storage/selection.cpp
        # The paused video's menu (tst_ui_aspectmenu): ItemActions' info
        # panel, and the aspect it chooses.
        ${APP_SRC}/presentation/ui/info.h ${APP_SRC}/presentation/ui/info.cpp
        ${APP_SRC}/media/playback/videoaspect.h ${APP_SRC}/media/playback/videoaspect.cpp
        ${APP_SRC}/media/playback/framepacing.h ${APP_SRC}/media/playback/framepacing.cpp
        # The Downloads tab's (tst_ui_downloads): the real list, yt-dlp the
        # host's own, the storage a temporary folder.
        ${APP_SRC}/jobs/downloadmanager.h ${APP_SRC}/jobs/downloadmanager.cpp
        ${APP_SRC}/android/notify/latestcall.h ${APP_SRC}/android/notify/latestcall.cpp
        ${APP_SRC}/android/notify/progressnotification.h ${APP_SRC}/android/notify/progressnotification.cpp
        # The tags of the files kept, by rule34's API (tst_ui_scriptbridge).
        ${APP_SRC}/jobs/tagscan.h ${APP_SRC}/jobs/tagscan.cpp
        ${APP_SRC}/jobs/tagwalk.h ${APP_SRC}/jobs/tagwalk.cpp
        # The tags window (tst_ui_homesearch): its list and the tags' cache.
        ${APP_SRC}/library/search/tagbrowser.h ${APP_SRC}/library/search/tagbrowser.cpp
        ${APP_SRC}/library/database/tagcache.h ${APP_SRC}/library/database/tagcache.cpp
        ${APP_SRC}/library/database/tagentry.h ${APP_SRC}/core/qtreflect.h
        # An image board's post (DownloadManager::fetchPost, fillTags): the
        # import, the tags into the file, gallery-dl.
        ${APP_SRC}/library/post/postimport.h ${APP_SRC}/library/post/postimport.cpp
        # The TagScan's last way to a file's post: its name.
        ${APP_SRC}/library/post/postname.h ${APP_SRC}/library/post/postname.cpp
        ${APP_SRC}/library/post/tagfile.h ${APP_SRC}/library/post/tagfile.cpp
        ${APP_SRC}/library/post/gifxmp.h ${APP_SRC}/library/post/gifxmp.cpp
        ${APP_SRC}/connection/gallery/gallerydl.h ${APP_SRC}/connection/gallery/gallerydl.cpp
        ${APP_SRC}/connection/gallery/boardlogins.h ${APP_SRC}/connection/gallery/boardlogins.cpp
        ${APP_SRC}/connection/gallery/tagapi.h ${APP_SRC}/connection/gallery/tagapi.cpp
        ${APP_SRC}/connection/web/filefetch.h ${APP_SRC}/connection/web/filefetch.cpp
        ${APP_SRC}/connection/web/curlcerts.h ${APP_SRC}/connection/web/curlcerts.cpp
        ${APP_SRC}/storage/treepath.h ${APP_SRC}/storage/treepath.cpp
        ${APP_SRC}/storage/folderpicker.h ${APP_SRC}/storage/folderpicker.cpp
        ${APP_SRC}/connection/web/ytdlp.h ${APP_SRC}/connection/web/ytdlp.cpp
        ${APP_SRC}/connection/link/linkanswer.h ${APP_SRC}/connection/link/linkanswer.cpp
        ${APP_SRC}/connection/link/listpages.h ${APP_SRC}/connection/link/listpages.cpp
        ${APP_SRC}/connection/web/ytdlpattempts.h ${APP_SRC}/connection/web/ytdlpattempts.cpp
        ${APP_SRC}/android/notify/notifications.h ${APP_SRC}/android/notify/notifications.cpp
        ${APP_SRC}/core/threadpriority.h
        # The app's log: the code above logs through it (applogcalls.h), and
        # the screen tests link AppTypes, not app_under_test.
        ${APP_SRC}/core/applog/applog.h ${APP_SRC}/core/applog/applog.cpp
        ${APP_SRC}/core/applog/applogcalls.h ${APP_SRC}/core/applog/categories.h
        ${APP_SRC}/core/logfile.h ${APP_SRC}/core/logfile.cpp
        ${APP_SRC}/core/deviceinfo.h ${APP_SRC}/core/deviceinfo.cpp
        ${APP_SRC}/core/processor.h ${APP_SRC}/core/processor.cpp
        # The video's statistics (tst_ui_statspanel).
        ${APP_SRC}/media/stats/framestats.h ${APP_SRC}/media/stats/framestats.cpp
        ${APP_SRC}/media/stats/gputimer.h ${APP_SRC}/media/stats/gputimer.cpp
        ${APP_SRC}/media/stats/usage.h ${APP_SRC}/media/stats/usage.cpp
        ${APP_SRC}/media/stats/videostats.h ${APP_SRC}/media/stats/videostats.cpp
        ${APP_SRC}/media/stats/framegraph.h ${APP_SRC}/media/stats/framegraph.cpp
        ${APP_SRC}/android/app/powerstate.h ${APP_SRC}/android/app/powerstate.cpp
        ${APP_SRC}/connection/bridge/logstream.h ${APP_SRC}/connection/bridge/logstream.cpp
        ${APP_SRC}/connection/bridge/systemreports.h ${APP_SRC}/connection/bridge/systemreports.cpp
        ${APP_SRC}/core/logexport.h ${APP_SRC}/core/logexport.cpp
        ${APP_SRC}/core/modalthread.h ${APP_SRC}/core/modalthread.cpp
        ${APP_SRC}/core/threadwatch.h ${APP_SRC}/core/threadwatch.cpp
        # The profiler (tst_ui_profiler), which the commands and the watch use.
        ${APP_SRC}/core/profiler/sampler.h ${APP_SRC}/core/profiler/sampler.cpp
        ${APP_SRC}/core/profiler/symbols.h ${APP_SRC}/core/profiler/symbols.cpp
        ${APP_SRC}/core/profiler/calltree.h ${APP_SRC}/core/profiler/calltree.cpp
        ${APP_SRC}/core/profiler/stacktext.h ${APP_SRC}/core/profiler/stacktext.cpp
        ${APP_SRC}/core/profiler/profiler.h ${APP_SRC}/core/profiler/profiler.cpp
        ${APP_SRC}/android/app/logcat.h ${APP_SRC}/android/app/logcat.cpp
        stubs/filebrowser_stub.cpp
        stubs/scenepreview_stub.h
        ${APP_SRC}/media/thumbs/liftedframes.h ${APP_SRC}/media/thumbs/liftedframes.cpp
        stubs/playersession_stub.h
        # The player's controls (tst_ui_playercontrols).
        stubs/seekpreview_stub.h
        # Image Board Helper's section (tst_ui_scriptbridge): the real server,
        # with the protocol below.
        ${APP_SRC}/connection/bridge/bridgeserver.h ${APP_SRC}/connection/bridge/bridgeserver.cpp
        ${APP_SRC}/connection/bridge/bridgehost.h ${APP_SRC}/connection/bridge/bridgehost.cpp
        ${APP_SRC}/connection/bridge/protocolapp.h ${APP_SRC}/connection/bridge/protocolapp.cpp
        ${APP_SRC}/connection/bridge/appline.h ${APP_SRC}/connection/bridge/appline.cpp
        ${APP_SRC}/connection/bridge/bridgeapp.h ${APP_SRC}/connection/bridge/bridgeapp.cpp
        ${APP_SRC}/android/app/appexit.h ${APP_SRC}/android/app/appexit.cpp
        ${APP_SRC}/android/app/bridgetile.h ${APP_SRC}/android/app/bridgetile.cpp
        # The debug bridge, built as in the debug app (tst_ui_debugbridge).
        ${APP_SRC}/connection/bridge/debugbridge.h ${APP_SRC}/connection/bridge/debugbridge.cpp
        # The app's commands, which the debug bridge's command() calls.
        ${APP_SRC}/core/commands/appcommands.h ${APP_SRC}/core/commands/appcommands.cpp
        ${APP_SRC}/presentation/logwindow/logmodel.h ${APP_SRC}/presentation/logwindow/logmodel.cpp
        ${APP_SRC}/core/applog/ringfeed.h
        # The one info window (tst_ui_infowindow): its reader, its page.
        ${APP_SRC}/media/info/infopage.h
        ${APP_SRC}/media/info/infowriter.h ${APP_SRC}/media/info/infowriter.cpp
        ${APP_SRC}/media/info/inforeader.h ${APP_SRC}/media/info/inforeader.cpp
        # A GIF moving in a tile (tst_ui_animatedpicture), by owl::image.
        ${APP_SRC}/media/images/animatedpicture.h ${APP_SRC}/media/images/animatedpicture.cpp
        # A long picture's blocks of 256 rows (tst_ui_longpicture), by
        # owl::image; on a GPU that samples ASTC, made ASTC by GpuAstc (never
        # offscreen: the blocks stay pixels here).
        ${APP_SRC}/media/images/stripreader.h ${APP_SRC}/media/images/stripreader.cpp
        ${APP_SRC}/media/thumbs/gpuastc.h ${APP_SRC}/media/thumbs/gpuastc.cpp
        ${APP_SRC}/media/thumbs/gpuformats.h ${APP_SRC}/media/thumbs/gpuformats.cpp
        ${APP_SRC}/media/thumbs/compressedtexture.h ${APP_SRC}/media/thumbs/compressedtexture.cpp
        # The OpenGL ES demo (tst_ui_cube).
        ${APP_SRC}/presentation/demo/cubeworld.h ${APP_SRC}/presentation/demo/cubeworld.cpp
        ${APP_SRC}/presentation/demo/environment.h ${APP_SRC}/presentation/demo/environment.cpp
        ${APP_SRC}/presentation/demo/cubeview.h ${APP_SRC}/presentation/demo/cubeview.cpp
        # The button that makes every thumbnail (tst_ui_thumbsettings).
        ${APP_SRC}/media/thumbs/thumbcache.h ${APP_SRC}/media/thumbs/thumbcache.cpp
    DEPENDENCIES QtQuick
)
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/credits.cmake)
owl_add_credits(AppTypes)
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/cubedemo.cmake)
owl_add_cube_demo(AppTypes)
qt_add_resources(AppTypes "bridge_protocol"
    PREFIX "/ts"
    BASE "${APP_SRC}/ts/dist"
    FILES "${APP_SRC}/ts/dist/bridge.mjs" "${APP_SRC}/ts/dist/debug.mjs")
qt_add_resources(AppTypes "graph_shaders"
    PREFIX "/shaders"
    BASE "${APP_SRC}/media/stats"
    FILES "${APP_SRC}/media/stats/framegraph.vert.gles"
        "${APP_SRC}/media/stats/framegraph.frag.gles")
target_include_directories(AppTypes PUBLIC ${OWL_SOURCE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}/stubs ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(AppTypes PUBLIC
    sounds
    Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::Test
    Qt6::Multimedia cpuid::cpuid reflectcpp::reflectcpp unofficial::sqlite3::sqlite3 CURL::libcurl
    TagLib::tag Exiv2::exiv2lib owl::owl owl::serial owl::qt-core
        owl::qt-log owl::qt-async)
# The reader's files (FFmpeg, TagLib, Exiv2) and the OWL_* macros its
# static_assert needs, only while AppTypes compiles: PRIVATE keeps them off
# the screen tests' own sources, and the libraries still reach their link.
target_link_libraries(AppTypes PRIVATE owl::fileinfo owl::image owl::texture
    owl::gl owl::glesk)

# add_ui_test(<name> [sources...]): tst_ui_<name>.cpp with the harness
# (ui/uiharness.h), the app's QML modules and its C++ types, run offscreen.
function(add_ui_test name)
    add_executable(tst_ui_${name} tst_ui_${name}.cpp
        ui/uiharness.h ui/uiharness.cpp ${ARGN})
    target_include_directories(tst_ui_${name} PRIVATE ${OWL_SOURCE_DIRS} ui)
    target_link_libraries(tst_ui_${name} PRIVATE
        Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Test
        AppTypes AppTypesplugin Configplugin MediaControlsplugin
        Uiplugin)
    add_test(NAME ui_${name} COMMAND tst_ui_${name})
    set_tests_properties(ui_${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QML_IMPORT_TRACE=1")
endfunction()

add_ui_test(playlisttabs)
add_ui_test(drawer)
add_ui_test(tileview)
add_ui_test(playlistsdialog)
add_ui_test(statusnotice)
add_ui_test(scenethumbnail)
add_ui_test(searchbox)
add_ui_test(homeplaylists)
add_ui_test(returnbutton)
add_ui_test(debugbridge)
add_ui_test(downloads)
add_ui_test(downloadfolders)
add_ui_test(scriptbridge)
add_ui_test(hometitles)
add_ui_test(viewmenu)
# The debuggable apps' own profiler: recorded, the graph, the call stacks.
add_ui_test(profiler)
add_ui_test(feednav)
# A GIF playing in a tile, at most four at once (2026-12-16).
add_ui_test(animatedpicture)
# A double tap zooms a picture in full screen (2026-12-16).
add_ui_test(videogestures)
add_ui_test(stagestrip)
add_ui_test(homerail)
add_ui_test(homeback)
# The lamp's depth on the Home lies under the list, never over a tile's
# picture (2026-12-20).
add_ui_test(homeshade)
# A comic in the masonry shows its file in strips at the tile's width
# (2026-12-20).
add_ui_test(longpicture)
add_ui_test(preload)
# The search by tags on screen: the Home's suggestions and filters, and a
# playlist's (2026-12-08).
add_ui_test(homesearch)
add_ui_test(homesteps)
# The buttons' click, and the step forward's sound in its place.
add_ui_test(sounds)
# The playback bar's menu, the speeds, in the app's glass.
add_ui_test(ratemenu)
# The same icons, drawn, over what is behind them.
add_ui_test(fileicons)
# A folder's icon by its name, and the credits.
add_ui_test(foldericons)
add_ui_test(credits)
# The technical info in the info window (2026-12-23).
add_ui_test(appinfo)
add_ui_test(playlistsearch)
add_ui_test(appearance)
add_ui_test(infowindow)
# The sections' numbers (owl::fileinfo::Section) name the window's items.
target_link_libraries(tst_ui_infowindow PRIVATE owl::fileinfo)
add_ui_test(itemmenu)
add_ui_test(fullscreenfill)
add_ui_test(lighttheme)
add_ui_test(tabwindow)
add_ui_test(icontabs)
add_ui_test(icons)
add_ui_test(glass)
add_ui_test(controlssurface)
add_ui_test(topcorner)
add_ui_test(edgepulls)
add_ui_test(restartbutton)
add_ui_test(toast)
# A web link another app opened: Watch, Download or Cancel (LinkChoice).
add_ui_test(linkchoice)
add_ui_test(scrolltop)
add_ui_test(idlehide)
add_ui_test(backscope)
add_ui_test(thumbsettings)
add_ui_test(selection)
# A tap on a Permissions row asks for that access (2026-12-23).
add_ui_test(accesssettings)
# Settings → Playback's sound boost, a slider (2026-12-23).
add_ui_test(soundboost)
# Two fingers on the video: a zoom, or the brightness (2026-12-23).
add_ui_test(twofingers)
# Settings → Files' tags: a folder every level down and Redo all
# (2026-12-14).
add_ui_test(tagscansettings)
# The paused video's menu and its aspect submenu (2026-11-28).
add_ui_test(aspectmenu)
# Every text drawn as a kind of DrawText, again on a theme change
# (2026-11-29).
add_ui_test(drawtext)
add_ui_test(logwindow)
# No touch reaches what is behind a modal (DrawModal, 2026-12-22).
add_ui_test(modal)
# A seek bar nobody sees draws nothing (2026-12-22).
add_ui_test(seekbar)
# The player's controls: a video's alone, never over a picture (2026-12-25).
add_ui_test(playercontrols)
add_ui_test(onscreenimage)
# `blur on`: no thumbnail shows what is in it (2026-12-26).
add_ui_test(thumbblur)
# The live statistics over the video (2026-12-24), and their GLES graph.
add_ui_test(statspanel)
# The OpenGL ES demo: held open in the technical info, turned and pinched
# (2026-12-25).
add_ui_test(cube)
# Without the import trace, so what the QML says shows (its lines took up
# the test's warning budget, and the failure said nothing).
set_tests_properties(ui_aspectmenu PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
# The screen tests that look at what a shader draws (RectangularShadow's
# shadows, MultiEffect's blur): offscreen, Qt Quick falls back to its
# software scene graph, which runs no shader, and they skip. On an X server
# (the ci preset: xcb on the Run step's Xvfb, OpenGL through Mesa's
# llvmpipe) they draw and are checked.
set(UI_GPU_PLATFORM offscreen CACHE STRING
    "QT_QPA_PLATFORM of the screen tests that need shaders (xcb needs DISPLAY)")
foreach(name glass homerail controlssurface statspanel cube thumbblur)
    set_tests_properties(ui_${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=${UI_GPU_PLATFORM};QML_IMPORT_TRACE=1")
endforeach()
set_tests_properties(gputexture PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=${UI_GPU_PLATFORM}")
# The translations (AppTranslator): the app's own .ts, made into a .qm by
# lrelease and built in at the app's resource path, :/i18n/ (the root
# CMakeLists.txt), and the Language section switching the texts live.
find_package(Qt6 REQUIRED COMPONENTS LinguistTools)
add_ui_test(translation ${APP_SRC}/presentation/ui/apptranslator.h ${APP_SRC}/presentation/ui/apptranslator.cpp)
qt_add_lrelease(
    TS_FILES "${APP_SRC}/../i18n/qtmediaplayer_pt_BR.ts"
    QM_FILES_OUTPUT_VARIABLE translation_qm_files)
qt_add_resources(tst_ui_translation "translations"
    PREFIX "/i18n"
    BASE "${CMAKE_CURRENT_BINARY_DIR}"
    FILES ${translation_qm_files})
