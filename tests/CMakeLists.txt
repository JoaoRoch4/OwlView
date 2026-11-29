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
# The posts' tags inside videos (TagFile).
find_package(taglib CONFIG REQUIRED)
# ... and inside pictures, as XMP.
find_package(exiv2 CONFIG REQUIRED)

set(APP_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src)
# The app's version, as the app reads it (appversion_value.h, here).
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/appversion.cmake)
# The tests' fixtures (tests/data/), read where they are.
add_compile_definitions(TESTS_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")

enable_testing()

# add_qt_test(<name> <sources...>): tst_<name>.cpp plus the app sources it
# links, as a CTest test run without a display. The app sources (and the
# stubs) of every test go into one static library, app_under_test, made at
# the end: each was compiled again for each test that named it (200 compiles
# of 39 files, most of the cloud's 15 minutes, 2026-11-16). The linker takes
# from it only what a test uses, as before.
# AppBase and QtObj, the roots of the app's classes, which every test
# compiles one of.
set_property(GLOBAL PROPERTY APP_UNDER_TEST_SOURCES
    ${APP_SRC}/appbase.h ${APP_SRC}/qtobj.h ${APP_SRC}/qtobj.cpp)
function(add_qt_test name)
    set_property(GLOBAL APPEND PROPERTY APP_UNDER_TEST_SOURCES ${ARGN})
    add_executable(tst_${name} tst_${name}.cpp)
    target_include_directories(tst_${name} PRIVATE ${APP_SRC})
    target_link_libraries(tst_${name} PRIVATE
        app_under_test
        Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::Test
        reflectcpp::reflectcpp)
    add_test(NAME ${name} COMMAND tst_${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

# What most tests need: the playlist with its state file, and a ThumbService
# that knows nothing (the real one decodes through Android and libwebp).
set(PLAYLIST_SOURCES
    ${APP_SRC}/playlistmodel.h ${APP_SRC}/playlistmodel.cpp
    ${APP_SRC}/entryorder.h ${APP_SRC}/entryorder.cpp
    ${APP_SRC}/mediadb.h ${APP_SRC}/mediadb.cpp
    ${APP_SRC}/posttags.h ${APP_SRC}/posttags.cpp
    ${APP_SRC}/linkname.h ${APP_SRC}/linkname.cpp
    ${APP_SRC}/statefile.h ${APP_SRC}/statefile.cpp
    ${APP_SRC}/mediakind.h ${APP_SRC}/mediakind.cpp
    ${APP_SRC}/naturalorder.h ${APP_SRC}/naturalorder.cpp
    ${APP_SRC}/mediaentry.h ${APP_SRC}/mediaentry.cpp
    ${APP_SRC}/medialist.h ${APP_SRC}/medialist.cpp
    ${APP_SRC}/playqueue.h ${APP_SRC}/playqueue.cpp
    ${APP_SRC}/thumbservice.h stubs/thumbservice_stub.cpp)

add_qt_test(naturalorder ${APP_SRC}/naturalorder.h ${APP_SRC}/naturalorder.cpp)
# gallery-dl's metadata as Hydrus-style tags (the image boards' downloads).
add_qt_test(posttags ${APP_SRC}/posttags.h ${APP_SRC}/posttags.cpp)
# The posts' tags inside the files, each format its own way.
add_qt_test(tagfile ${APP_SRC}/tagfile.h ${APP_SRC}/tagfile.cpp
    ${APP_SRC}/gifxmp.h ${APP_SRC}/gifxmp.cpp
    ${APP_SRC}/posttags.h ${APP_SRC}/posttags.cpp)
# gallery-dl in a process of its own (a stand-in script plays it).
add_qt_test(gallerydl ${APP_SRC}/gallerydl.h ${APP_SRC}/gallerydl.cpp)
# A link opened from another app: asked to watch or download (LinkChoice).
add_qt_test(linkprompt ${APP_SRC}/linkprompt.h ${APP_SRC}/linkprompt.cpp)
# rule34's API key and login cookie, kept private.
add_qt_test(boardlogins ${APP_SRC}/boardlogins.h ${APP_SRC}/boardlogins.cpp
    ${APP_SRC}/statefile.h ${APP_SRC}/statefile.cpp
    ${APP_SRC}/gallerydl.h ${APP_SRC}/gallerydl.cpp)
# A post's import: the tags into the file, then the database.
add_qt_test(postimport ${APP_SRC}/postimport.h ${APP_SRC}/postimport.cpp
    ${APP_SRC}/tagfile.h ${APP_SRC}/tagfile.cpp
    ${APP_SRC}/gifxmp.h ${APP_SRC}/gifxmp.cpp
    ${APP_SRC}/mediadb.h ${APP_SRC}/mediadb.cpp
    ${APP_SRC}/entryorder.h ${APP_SRC}/entryorder.cpp
    ${APP_SRC}/naturalorder.h ${APP_SRC}/naturalorder.cpp
    ${APP_SRC}/mediakind.h ${APP_SRC}/mediakind.cpp
    ${APP_SRC}/linkname.h ${APP_SRC}/linkname.cpp
    ${APP_SRC}/posttags.h ${APP_SRC}/posttags.cpp
    ${APP_SRC}/gallerydl.h ${APP_SRC}/gallerydl.cpp)
# A GIF's XMP block, which no library writes.
add_qt_test(gifxmp ${APP_SRC}/gifxmp.h ${APP_SRC}/gifxmp.cpp)
add_qt_test(devoptions ${APP_SRC}/devoptions.h ${APP_SRC}/devoptions.cpp)
add_qt_test(threadpriority ${APP_SRC}/threadpriority.h)
add_qt_test(thumbqueue ${APP_SRC}/thumbqueue.h)
add_qt_test(scrubplace ${APP_SRC}/scrubplace.h)
# The debug bridge's log in memory (debuglog.h).
add_qt_test(debuglog ${APP_SRC}/debuglog.h ${APP_SRC}/debuglog.cpp)
add_qt_test(thumbprobe ${APP_SRC}/thumbprobe.h)
add_qt_test(framepacing ${APP_SRC}/framepacing.h ${APP_SRC}/framepacing.cpp)
# How the video fills its frame, as the paused video's menu chooses
# (2026-11-28).
# The thumbnails' pages on disk, plain and compressed side by side
# (2026-11-28).
add_qt_test(thumbpages ${APP_SRC}/thumbpages.h ${APP_SRC}/thumbpages.cpp)
# The app's log on disk, a file per run (2026-11-28).
add_qt_test(logfile ${APP_SRC}/logfile.h ${APP_SRC}/logfile.cpp)
# The app's version (VERSION, through the app's own cmake/appversion.cmake:
# appversion_value.h in this binary dir).
add_qt_test(appversion ${APP_SRC}/inforows.h ${APP_SRC}/appversion.h
    ${APP_SRC}/appversion.cpp)
# The app's one light, its glows and shadows (2026-11-28).
add_qt_test(lamp ${APP_SRC}/draw.h ${APP_SRC}/draw.cpp
    ${APP_SRC}/lamp.h ${APP_SRC}/lamp.cpp
    ${APP_SRC}/render.h ${APP_SRC}/render.cpp ${APP_SRC}/staticvalues.h
    ${APP_SRC}/colors.h ${APP_SRC}/colors.cpp
    ${APP_SRC}/preferences.h ${APP_SRC}/preferences.cpp
    ${APP_SRC}/applocale.h ${APP_SRC}/applocale.cpp)
add_qt_test(videoaspect ${APP_SRC}/videoaspect.h ${APP_SRC}/videoaspect.cpp
    ${APP_SRC}/framepacing.h ${APP_SRC}/framepacing.cpp
    ${APP_SRC}/preferences.h ${APP_SRC}/preferences.cpp
    ${APP_SRC}/applocale.h ${APP_SRC}/applocale.cpp)
add_qt_test(previewrub ${APP_SRC}/previewrub.h ${APP_SRC}/previewrub.cpp)
# The downloads' list, cancel and retry: yt-dlp is the host's own (QProcess)
# here, and the storage a temporary folder (stubs/filebrowser_stub.cpp).
add_qt_test(downloadmanager
    ${APP_SRC}/downloadmanager.h ${APP_SRC}/downloadmanager.cpp
    ${APP_SRC}/ytdlp.h ${APP_SRC}/ytdlp.cpp
    ${APP_SRC}/ytdlpattempts.h ${APP_SRC}/ytdlpattempts.cpp
    ${APP_SRC}/linkname.h ${APP_SRC}/linkname.cpp
    ${APP_SRC}/mediakind.h ${APP_SRC}/mediakind.cpp
    ${APP_SRC}/statefile.h ${APP_SRC}/statefile.cpp
    ${APP_SRC}/notifications.h ${APP_SRC}/notifications.cpp
    ${APP_SRC}/threadpriority.h ${APP_SRC}/enumor.h
    stubs/filebrowser_stub.cpp
    ${APP_SRC}/filefetch.h ${APP_SRC}/filefetch.cpp
    ${APP_SRC}/curlcerts.h ${APP_SRC}/curlcerts.cpp
    ${APP_SRC}/treepath.h ${APP_SRC}/treepath.cpp
    ${APP_SRC}/folderpicker.h ${APP_SRC}/folderpicker.cpp
    ${APP_SRC}/thumbservice.h stubs/thumbservice_stub.cpp
    ${APP_SRC}/posttags.h ${APP_SRC}/posttags.cpp
    ${APP_SRC}/postimport.h ${APP_SRC}/postimport.cpp
    ${APP_SRC}/tagfile.h ${APP_SRC}/tagfile.cpp
    ${APP_SRC}/gifxmp.h ${APP_SRC}/gifxmp.cpp
    ${APP_SRC}/gallerydl.h ${APP_SRC}/gallerydl.cpp
    ${APP_SRC}/mediadb.h ${APP_SRC}/mediadb.cpp
    ${APP_SRC}/entryorder.h ${APP_SRC}/entryorder.cpp
    ${APP_SRC}/naturalorder.h ${APP_SRC}/naturalorder.cpp)
# Pictures come by libcurl, from a web server in the test (httpstub.h).
target_link_libraries(tst_downloadmanager PRIVATE CURL::libcurl Qt6::Network)
add_qt_test(enumor ${APP_SRC}/enumor.h)
add_qt_test(timetext ${APP_SRC}/timetext.h ${APP_SRC}/timetext.cpp)
add_qt_test(ytdlpattempts ${APP_SRC}/ytdlpattempts.h ${APP_SRC}/ytdlpattempts.cpp
    ${APP_SRC}/linkname.h ${APP_SRC}/linkname.cpp
    ${APP_SRC}/mediakind.h ${APP_SRC}/mediakind.cpp)
add_qt_test(linkname ${APP_SRC}/linkname.h ${APP_SRC}/linkname.cpp)
add_qt_test(appaccess ${APP_SRC}/appaccess.h ${APP_SRC}/appaccess.cpp)
# Android's Back through the places the app went (BackStack).
add_qt_test(backstack ${APP_SRC}/backstack.h ${APP_SRC}/backstack.cpp)
add_qt_test(linkkinds ${APP_SRC}/linkkinds.h ${APP_SRC}/linkkinds.cpp
    ${APP_SRC}/statefile.h ${APP_SRC}/statefile.cpp
    ${APP_SRC}/linkname.h ${APP_SRC}/linkname.cpp
    ${APP_SRC}/mediakind.h ${APP_SRC}/mediakind.cpp
    ${APP_SRC}/ytdlpattempts.h ${APP_SRC}/ytdlpattempts.cpp)
add_qt_test(homestream ${APP_SRC}/homeitems.h ${APP_SRC}/homestream.h
    ${APP_SRC}/homestream.cpp ${APP_SRC}/mediakind.h ${APP_SRC}/mediakind.cpp)
# The downloads' pictures through libcurl, against a web server in the test.
add_qt_test(filefetch ${APP_SRC}/filefetch.h ${APP_SRC}/filefetch.cpp
    ${APP_SRC}/curlcerts.h ${APP_SRC}/curlcerts.cpp)
target_link_libraries(tst_filefetch PRIVATE CURL::libcurl Qt6::Network)
# The downloads' folders, from the tree URI Android's folder picker gives.
add_qt_test(treepath ${APP_SRC}/treepath.h ${APP_SRC}/treepath.cpp)
add_qt_test(masonrylayout ${APP_SRC}/masonrylayout.h ${APP_SRC}/masonrylayout.cpp
    ${APP_SRC}/homeitems.h ${APP_SRC}/homestream.h ${APP_SRC}/homestream.cpp
    ${APP_SRC}/mediakind.h ${APP_SRC}/mediakind.cpp)
add_qt_test(mediakind ${APP_SRC}/mediakind.h ${APP_SRC}/mediakind.cpp)
add_qt_test(preferences ${APP_SRC}/preferences.h ${APP_SRC}/preferences.cpp
    ${APP_SRC}/applocale.h ${APP_SRC}/applocale.cpp)
# The palette, dark and light (2026-11-23).
add_qt_test(colors ${APP_SRC}/colors.h ${APP_SRC}/colors.cpp
    ${APP_SRC}/preferences.h ${APP_SRC}/preferences.cpp
    ${APP_SRC}/applocale.h ${APP_SRC}/applocale.cpp)
# What the app draws, as one tree of classes down to Draw (2026-11-23).
add_qt_test(draw ${APP_SRC}/draw.h ${APP_SRC}/draw.cpp
    ${APP_SRC}/drawwindows.h ${APP_SRC}/drawwindows.cpp
        ${APP_SRC}/lamp.h ${APP_SRC}/lamp.cpp
        ${APP_SRC}/render.h ${APP_SRC}/render.cpp ${APP_SRC}/staticvalues.h
    ${APP_SRC}/colors.h ${APP_SRC}/colors.cpp
    ${APP_SRC}/preferences.h ${APP_SRC}/preferences.cpp
    ${APP_SRC}/applocale.h ${APP_SRC}/applocale.cpp)
# Every text's look, as kinds of Draw read from TextValues' constexpr
# tables, the dark one and its light version (2026-11-29).
add_qt_test(drawtext ${APP_SRC}/draw.h ${APP_SRC}/draw.cpp
    ${APP_SRC}/drawtext.h ${APP_SRC}/drawtext.cpp ${APP_SRC}/textvalues.h
    ${APP_SRC}/lamp.h ${APP_SRC}/lamp.cpp
    ${APP_SRC}/render.h ${APP_SRC}/render.cpp ${APP_SRC}/staticvalues.h
    ${APP_SRC}/colors.h ${APP_SRC}/colors.cpp
    ${APP_SRC}/preferences.h ${APP_SRC}/preferences.cpp
    ${APP_SRC}/applocale.h ${APP_SRC}/applocale.cpp)
# Every tab bar's state, the settings' sections first (2026-11-24).
add_qt_test(tabs ${APP_SRC}/tabs.h ${APP_SRC}/tabs.cpp)
add_qt_test(animations ${APP_SRC}/animations.h ${APP_SRC}/animations.cpp)
# Image Board Helper's server: the transport with the real protocol
# (src/ts/dist/bridge.mjs in Qt's V4), over a fake app, through real sockets.
# The protocol's own cases are src/ts's (npm test).
add_qt_test(scriptbridge
    ${APP_SRC}/bridgeserver.h ${APP_SRC}/bridgeserver.cpp
    ${APP_SRC}/preferences.h ${APP_SRC}/preferences.cpp
    ${APP_SRC}/notifications.h ${APP_SRC}/notifications.cpp)
# The protocol at the app's own resource path (the root CMakeLists.txt).
qt_add_resources(tst_scriptbridge "bridge_protocol"
    PREFIX "/ts"
    BASE "${APP_SRC}/ts/dist"
    FILES "${APP_SRC}/ts/dist/bridge.mjs" "${APP_SRC}/ts/dist/debug.mjs")
# The debug bridge on the debug app's server: the override, /debug/* through
# the real protocol in V4 (debug.mjs beside bridge.mjs), over a fake part.
add_qt_test(debugbridge
    ${APP_SRC}/bridgeserver.h ${APP_SRC}/bridgeserver.cpp
    ${APP_SRC}/preferences.h ${APP_SRC}/preferences.cpp
    ${APP_SRC}/notifications.h ${APP_SRC}/notifications.cpp)
qt_add_resources(tst_debugbridge "debug_protocol"
    PREFIX "/ts"
    BASE "${APP_SRC}/ts/dist"
    FILES "${APP_SRC}/ts/dist/bridge.mjs" "${APP_SRC}/ts/dist/debug.mjs")
add_qt_test(foldermedia
    ${APP_SRC}/foldermedia.h ${APP_SRC}/foldermedia.cpp
    ${APP_SRC}/mediakind.h ${APP_SRC}/mediakind.cpp
    ${APP_SRC}/naturalorder.h ${APP_SRC}/naturalorder.cpp)
add_qt_test(imageinfo ${PLAYLIST_SOURCES} ${APP_SRC}/inforows.h
    ${APP_SRC}/imageinfo.h ${APP_SRC}/imageinfo.cpp)
add_qt_test(playlistmodel ${PLAYLIST_SOURCES})
add_qt_test(mediaentry ${PLAYLIST_SOURCES})
add_qt_test(historylist ${PLAYLIST_SOURCES} ${APP_SRC}/seendata.h
    ${APP_SRC}/historylist.h ${APP_SRC}/historylist.cpp)
add_qt_test(onlinelist ${PLAYLIST_SOURCES} ${APP_SRC}/seendata.h
    ${APP_SRC}/onlinelist.h ${APP_SRC}/onlinelist.cpp)
add_qt_test(snapshotqueue ${PLAYLIST_SOURCES} ${APP_SRC}/seendata.h
    ${APP_SRC}/historylist.h ${APP_SRC}/historylist.cpp
    ${APP_SRC}/snapshotqueue.h ${APP_SRC}/snapshotqueue.cpp)
add_qt_test(seedlists ${PLAYLIST_SOURCES} ${APP_SRC}/seendata.h
    ${APP_SRC}/historylist.h ${APP_SRC}/historylist.cpp
    ${APP_SRC}/seedlists.h ${APP_SRC}/seedlists.cpp)
add_qt_test(m3ufile ${PLAYLIST_SOURCES} ${APP_SRC}/m3ufile.h
    ${APP_SRC}/m3ufile.cpp)
add_qt_test(playlistsearch ${PLAYLIST_SOURCES}
    ${APP_SRC}/playlistsearch.h ${APP_SRC}/playlistsearch.cpp)
add_qt_test(viewtops ${APP_SRC}/viewtops.h ${APP_SRC}/viewtops.cpp
    ${APP_SRC}/statefile.h ${APP_SRC}/statefile.cpp)
add_qt_test(tilelayout
    ${APP_SRC}/tilelayout.h ${APP_SRC}/tilelayout.cpp
    ${APP_SRC}/justify.h ${APP_SRC}/justify.cpp)
set(LIBRARY_SOURCES ${PLAYLIST_SOURCES}
    ${APP_SRC}/playlistdata.h
    ${APP_SRC}/playlistlibrary.h ${APP_SRC}/playlistlibrary.cpp)
add_qt_test(playlistlibrary ${LIBRARY_SOURCES})
add_qt_test(positionbook ${LIBRARY_SOURCES}
    ${APP_SRC}/positionbook.h ${APP_SRC}/positionbook.cpp)
add_qt_test(medialists ${LIBRARY_SOURCES} ${APP_SRC}/seendata.h
    ${APP_SRC}/positionbook.h ${APP_SRC}/positionbook.cpp
    ${APP_SRC}/historylist.h ${APP_SRC}/historylist.cpp
    ${APP_SRC}/onlinelist.h ${APP_SRC}/onlinelist.cpp
    ${APP_SRC}/snapshotqueue.h ${APP_SRC}/snapshotqueue.cpp
    ${APP_SRC}/seedlists.h ${APP_SRC}/seedlists.cpp
    ${APP_SRC}/devicelist.h ${APP_SRC}/devicelist.cpp
    ${APP_SRC}/mediaindex.h ${APP_SRC}/mediaindex.cpp
    ${APP_SRC}/medialists.h ${APP_SRC}/medialists.cpp)
add_qt_test(devicelist ${PLAYLIST_SOURCES}
    ${APP_SRC}/mediaindex.h ${APP_SRC}/mediaindex.cpp
    ${APP_SRC}/devicelist.h ${APP_SRC}/devicelist.cpp)
add_qt_test(mediaindex
    ${APP_SRC}/mediaindex.h ${APP_SRC}/mediaindex.cpp
    ${APP_SRC}/mediakind.h ${APP_SRC}/mediakind.cpp
    ${APP_SRC}/mediadb.h ${APP_SRC}/mediadb.cpp
    ${APP_SRC}/posttags.h ${APP_SRC}/posttags.cpp
    ${APP_SRC}/entryorder.h ${APP_SRC}/entryorder.cpp
    ${APP_SRC}/naturalorder.h ${APP_SRC}/naturalorder.cpp)
# The app's database: the files' facts, the tags' tables.
add_qt_test(mediadb ${APP_SRC}/mediadb.h ${APP_SRC}/mediadb.cpp
    ${APP_SRC}/posttags.h ${APP_SRC}/posttags.cpp
    ${APP_SRC}/entryorder.h ${APP_SRC}/entryorder.cpp
    ${APP_SRC}/naturalorder.h ${APP_SRC}/naturalorder.cpp
    ${APP_SRC}/mediakind.h ${APP_SRC}/mediakind.cpp)
add_qt_test(homefeed ${LIBRARY_SOURCES} ${APP_SRC}/seendata.h
    ${APP_SRC}/positionbook.h ${APP_SRC}/positionbook.cpp
    ${APP_SRC}/historylist.h ${APP_SRC}/historylist.cpp
    ${APP_SRC}/onlinelist.h ${APP_SRC}/onlinelist.cpp
    ${APP_SRC}/snapshotqueue.h ${APP_SRC}/snapshotqueue.cpp
    ${APP_SRC}/seedlists.h ${APP_SRC}/seedlists.cpp
    ${APP_SRC}/medialists.h ${APP_SRC}/medialists.cpp
    ${APP_SRC}/devicelist.h ${APP_SRC}/devicelist.cpp
    ${APP_SRC}/mediaindex.h ${APP_SRC}/mediaindex.cpp
    ${APP_SRC}/homefeed.h ${APP_SRC}/homefeed.cpp
    ${APP_SRC}/homeitems.h ${APP_SRC}/homestream.h ${APP_SRC}/homestream.cpp
    ${APP_SRC}/timetext.h ${APP_SRC}/timetext.cpp
    ${APP_SRC}/enumor.h
    ${APP_SRC}/tilelayout.h ${APP_SRC}/tilelayout.cpp
    ${APP_SRC}/justify.h ${APP_SRC}/justify.cpp)

# The library add_qt_test() gathered, each source once.
get_property(app_under_test_sources GLOBAL PROPERTY APP_UNDER_TEST_SOURCES)
list(REMOVE_DUPLICATES app_under_test_sources)
add_library(app_under_test STATIC ${app_under_test_sources})
target_include_directories(app_under_test PUBLIC ${APP_SRC}
    ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(app_under_test PUBLIC
    Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick reflectcpp::reflectcpp
    unofficial::sqlite3::sqlite3 TagLib::tag Exiv2::exiv2lib)

# The screen tests (tst_ui_*, the user's rule of 2026-11-15: every addition is
# also tested by tapping and dragging): the app's own QML modules, built here
# with the same URIs, and its C++ types as the io.qt.filenameprovider module,
# so the QML under test runs on the real models. Stubs only where Android or
# the hardware would come in (ThumbService). QML compiled to bytecode only, as
# the app's default build.
set(QT_QML_GENERATE_QMLLS_INI OFF)
add_subdirectory(../Config app/Config)
add_subdirectory(../MediaControls app/MediaControls)
add_subdirectory(../MediaPlayer app/MediaPlayer)
set_target_properties(Config MediaControls MediaPlayer PROPERTIES
    QT_QMLCACHEGEN_ARGUMENTS --only-bytecode)

qt_add_library(AppTypes STATIC)
qt_add_qml_module(AppTypes
    URI "io.qt.filenameprovider"
    OUTPUT_DIRECTORY app/io/qt/filenameprovider
    SOURCES
        ${LIBRARY_SOURCES} ${APP_SRC}/seendata.h
        ${APP_SRC}/appbase.h ${APP_SRC}/qtobj.h ${APP_SRC}/qtobj.cpp
        ${APP_SRC}/positionbook.h ${APP_SRC}/positionbook.cpp
        ${APP_SRC}/historylist.h ${APP_SRC}/historylist.cpp
        ${APP_SRC}/backstack.h ${APP_SRC}/backstack.cpp
        ${APP_SRC}/onlinelist.h ${APP_SRC}/onlinelist.cpp
        ${APP_SRC}/snapshotqueue.h ${APP_SRC}/snapshotqueue.cpp
        ${APP_SRC}/seedlists.h ${APP_SRC}/seedlists.cpp
        # The home screen's (tst_ui_hometitles): the feed and its tiles.
        ${APP_SRC}/homefeed.h ${APP_SRC}/homefeed.cpp
        ${APP_SRC}/homeitems.h
        ${APP_SRC}/homestream.h ${APP_SRC}/homestream.cpp
        ${APP_SRC}/masonrylayout.h ${APP_SRC}/masonrylayout.cpp
        # The home rail's swipe (tst_ui_homerail).
        ${APP_SRC}/hittest.h ${APP_SRC}/hittest.cpp
        # Every window's look (GlassSurface reads a DrawWindows), and the
        # palette Config forwards to.
        ${APP_SRC}/colors.h ${APP_SRC}/colors.cpp
        ${APP_SRC}/draw.h ${APP_SRC}/draw.cpp
        ${APP_SRC}/drawwindows.h ${APP_SRC}/drawwindows.cpp
        # Every text's look (DrawnText reads a DrawText kind).
        ${APP_SRC}/drawtext.h ${APP_SRC}/drawtext.cpp ${APP_SRC}/textvalues.h
        ${APP_SRC}/lamp.h ${APP_SRC}/lamp.cpp
        ${APP_SRC}/render.h ${APP_SRC}/render.cpp ${APP_SRC}/staticvalues.h
        # Every tab bar's state (SettingsPanel's SettingsTabs).
        ${APP_SRC}/tabs.h ${APP_SRC}/tabs.cpp
        # Every movement's timing (the drawers, the bars, the tabs…).
        ${APP_SRC}/animations.h ${APP_SRC}/animations.cpp
        ${APP_SRC}/medialists.h ${APP_SRC}/medialists.cpp
        ${APP_SRC}/devicelist.h ${APP_SRC}/devicelist.cpp
        ${APP_SRC}/mediaindex.h ${APP_SRC}/mediaindex.cpp
        ${APP_SRC}/playlistsearch.h ${APP_SRC}/playlistsearch.cpp
        ${APP_SRC}/tilelayout.h ${APP_SRC}/tilelayout.cpp
        ${APP_SRC}/justify.h ${APP_SRC}/justify.cpp
        ${APP_SRC}/timetext.h ${APP_SRC}/timetext.cpp
        ${APP_SRC}/preferences.h ${APP_SRC}/preferences.cpp
        ${APP_SRC}/applocale.h ${APP_SRC}/applocale.cpp
        ${APP_SRC}/enumor.h
        # The drawer's (tst_ui_drawer): the light ones as they are, stubs
        # where Android or the hardware would come in.
        ${APP_SRC}/haptics.h ${APP_SRC}/haptics.cpp
        ${APP_SRC}/keyboard.h ${APP_SRC}/keyboard.cpp
        ${APP_SRC}/clipboard.h ${APP_SRC}/clipboard.cpp
        ${APP_SRC}/inforows.h
        ${APP_SRC}/memorycare.h ${APP_SRC}/memorycare.cpp
        ${APP_SRC}/previewrub.h ${APP_SRC}/previewrub.cpp
        stubs/fileactions_stub.h stubs/fileactions_stub.cpp
        # The paused video's menu (tst_ui_aspectmenu): ItemActions' info
        # panel, and the aspect it chooses.
        ${APP_SRC}/info.h ${APP_SRC}/info.cpp
        ${APP_SRC}/fileinfo.h ${APP_SRC}/fileinfo.cpp
        ${APP_SRC}/videoaspect.h ${APP_SRC}/videoaspect.cpp
        ${APP_SRC}/framepacing.h ${APP_SRC}/framepacing.cpp
        # The Downloads tab's (tst_ui_downloads): the real list, yt-dlp the
        # host's own, the storage a temporary folder.
        ${APP_SRC}/downloadmanager.h ${APP_SRC}/downloadmanager.cpp
        ${APP_SRC}/filefetch.h ${APP_SRC}/filefetch.cpp
        ${APP_SRC}/curlcerts.h ${APP_SRC}/curlcerts.cpp
        ${APP_SRC}/treepath.h ${APP_SRC}/treepath.cpp
        ${APP_SRC}/folderpicker.h ${APP_SRC}/folderpicker.cpp
        ${APP_SRC}/ytdlp.h ${APP_SRC}/ytdlp.cpp
        ${APP_SRC}/ytdlpattempts.h ${APP_SRC}/ytdlpattempts.cpp
        ${APP_SRC}/notifications.h ${APP_SRC}/notifications.cpp
        ${APP_SRC}/threadpriority.h
        stubs/filebrowser_stub.cpp
        stubs/scenepreview_stub.h
        stubs/playersession_stub.h
        # Image Board Helper's section (tst_ui_scriptbridge): the real server,
        # with the protocol below.
        ${APP_SRC}/bridgeserver.h ${APP_SRC}/bridgeserver.cpp
        # The debug bridge, built as in the debug app (tst_ui_debugbridge).
        ${APP_SRC}/debugbridge.h ${APP_SRC}/debugbridge.cpp
        ${APP_SRC}/debuglog.h ${APP_SRC}/debuglog.cpp
    DEPENDENCIES QtQuick
)
target_compile_definitions(AppTypes PRIVATE MEDIAPLAYER_DEBUG_BRIDGE)
qt_add_resources(AppTypes "bridge_protocol"
    PREFIX "/ts"
    BASE "${APP_SRC}/ts/dist"
    FILES "${APP_SRC}/ts/dist/bridge.mjs" "${APP_SRC}/ts/dist/debug.mjs")
target_include_directories(AppTypes PUBLIC ${APP_SRC}
    ${CMAKE_CURRENT_SOURCE_DIR}/stubs)
target_link_libraries(AppTypes PUBLIC
    Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::Test
    reflectcpp::reflectcpp unofficial::sqlite3::sqlite3 CURL::libcurl)

# add_ui_test(<name> [sources...]): tst_ui_<name>.cpp with the harness
# (ui/uiharness.h), the app's QML modules and its C++ types, run offscreen.
function(add_ui_test name)
    add_executable(tst_ui_${name} tst_ui_${name}.cpp
        ui/uiharness.h ui/uiharness.cpp ${ARGN})
    target_include_directories(tst_ui_${name} PRIVATE ${APP_SRC} ui)
    target_link_libraries(tst_ui_${name} PRIVATE
        Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Test
        AppTypes AppTypesplugin Configplugin MediaControlsplugin
        MediaPlayerplugin)
    add_test(NAME ui_${name} COMMAND tst_ui_${name})
    set_tests_properties(ui_${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QML_IMPORT_TRACE=1")
endfunction()

add_ui_test(playlisttabs)
add_ui_test(drawer)
add_ui_test(centertransport)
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
add_ui_test(homerail)
add_ui_test(homeback)
add_ui_test(appearance)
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
# The paused video's menu and its aspect submenu (2026-11-28).
add_ui_test(aspectmenu)
# Every text drawn as a kind of DrawText, again on a theme change
# (2026-11-29).
add_ui_test(drawtext)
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
foreach(name glass homerail controlssurface)
    set_tests_properties(ui_${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=${UI_GPU_PLATFORM};QML_IMPORT_TRACE=1")
endforeach()
# The translations (AppTranslator): the app's own .ts, made into a .qm by
# lrelease and built in at the app's resource path, :/i18n/ (the root
# CMakeLists.txt), and the Language section switching the texts live.
find_package(Qt6 REQUIRED COMPONENTS LinguistTools)
add_ui_test(translation ${APP_SRC}/apptranslator.h ${APP_SRC}/apptranslator.cpp
    ${APP_SRC}/appaccess.h ${APP_SRC}/appaccess.cpp)
qt_add_lrelease(
    TS_FILES "${APP_SRC}/../i18n/qtmediaplayer_pt_BR.ts"
    QM_FILES_OUTPUT_VARIABLE translation_qm_files)
qt_add_resources(tst_ui_translation "translations"
    PREFIX "/i18n"
    BASE "${CMAKE_CURRENT_BINARY_DIR}"
    FILES ${translation_qm_files})
