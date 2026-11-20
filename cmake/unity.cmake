# Unity blocks and the QML modules' precompiled header (the user's request of
# 2026-11-16: "todos que já estão prontos ou pouco mexidos devem ir para uma
# unity com PCH pesado", in blocks). Included at the end of CMakeLists.txt,
# once every target exists.
#
# A block compiles its sources as one file (CMake's UNITY_BUILD_MODE GROUP):
# their headers are parsed once, and a QML block's eight AOT files took 61 s
# together at -O3 on the phone (346 MB at most), where each alone spends
# 15-20 s on the QML headers. Only stable sources go in a block; a source in
# no block compiles alone, as before (new files too).
#
# Before editing a source, take it out of its block: an edit to a member
# recompiles its whole block. A member is not in compile_commands.json (CMake
# lists the block's unity_*.cxx instead), so the checks (buildApk.py -C, the
# tidy target) skip it: the user's call, stable files need no clang-tidy;
# tidy.yml, run by hand, turns the blocks off and checks everything. clangd still knows its flags, from <build>/clangd/ (below).
# Keep a source out while it changes; put it back once it settles.
#
# Every block was compiled with -fsyntax-only on the phone on 2026-11-16 (no
# clash between anonymous-namespace names, the reason there was no unity
# build before). A new member can clash: build, and if two helpers share a
# name, move the file to another block or keep it out.
#
# -DMEDIAPLAYER_UNITY=OFF builds every source alone again.

option(MEDIAPLAYER_UNITY "Compile the stable sources in unity blocks" ON)

# mediaplayer_unity_blocks(<target> BLOCK:<name> <sources...> [BLOCK:<name>
# <sources...>]...): the sources after each BLOCK:<name> form that block.
function(mediaplayer_unity_blocks target)
    set_target_properties(${target} PROPERTIES
        UNITY_BUILD ON
        UNITY_BUILD_MODE GROUP)
    set(block "")
    foreach(item IN LISTS ARGN)
        if(item MATCHES "^BLOCK:(.+)$")
            set(block "${CMAKE_MATCH_1}")
        else()
            set_source_files_properties("${item}" TARGET_DIRECTORY ${target}
                PROPERTIES UNITY_GROUP "${block}")
        endif()
    endforeach()
endfunction()

# The QML files' C++ (qmlcachegen; bytecode, or with MEDIAPLAYER_QML_AOT
# compiled bindings), named after their module and file.
function(mediaplayer_qml_sources out module)
    get_target_property(dir ${module} BINARY_DIR)
    set(files "")
    foreach(name IN LISTS ARGN)
        if(name MATCHES "^BLOCK:")
            list(APPEND files "${name}")
        else()
            list(APPEND files "${dir}/.rcc/qmlcache/${module}_${name}_qml.cpp")
        endif()
    endforeach()
    set(${out} "${files}" PARENT_SCOPE)
endfunction()

# Every QML file's C++ includes these (70 of 70 in build-max, 2026-11-16), and
# nothing else of note: parsed once per module instead of once per file. The
# app's own PCH (CMakeLists.txt) can't be shared: another target, other flags.
set(MEDIAPLAYER_QML_PCH
    <type_traits>
    <cmath>
    <limits>
    <QtCore/qalgorithms.h>
    <QtCore/qcoreapplication.h>
    <QtCore/qdatetime.h>
    <QtCore/qhash.h>
    <QtCore/qobject.h>
    <QtCore/qrandom.h>
    <QtCore/qstring.h>
    <QtCore/qstringlist.h>
    <QtCore/qtimezone.h>
    <QtCore/qurl.h>
    <QtCore/qvariant.h>
    <QtQml/qjsengine.h>
    <QtQml/qjsprimitivevalue.h>
    <QtQml/qjsvalue.h>
    <QtQml/qqmlcomponent.h>
    <QtQml/qqmlcontext.h>
    <QtQml/qqmlengine.h>
    <QtQml/qqmllist.h>
    <QtQml/qqmlprivate.h>
)
foreach(module MediaPlayer MediaControls)
    target_precompile_headers(${module} PRIVATE ${MEDIAPLAYER_QML_PCH})
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        # As the app's: ccache reuses objects built with it.
        target_compile_options(${module} PRIVATE "SHELL:-Xclang -fno-pch-timestamp")
    endif()
endforeach()

# clangd's database (.clangd points at it): CMake's, with each block's members
# under their block's command (cmake/clangd_database.py says why). Made at
# every build that follows a configure, unity on or off.
if(Python3_FOUND)
    set(clangd_database ${CMAKE_BINARY_DIR}/clangd/compile_commands.json)
    add_custom_command(OUTPUT ${clangd_database}
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_SOURCE_DIR}/cmake/clangd_database.py ${CMAKE_BINARY_DIR}
        DEPENDS ${CMAKE_BINARY_DIR}/compile_commands.json
            ${CMAKE_SOURCE_DIR}/cmake/clangd_database.py
        COMMENT "clangd's compile database, with the unity blocks' members"
        VERBATIM
    )
    add_custom_target(clangd_database ALL DEPENDS ${clangd_database})
endif()

if(NOT MEDIAPLAYER_UNITY)
    return()
endif()

# The app's C++. Out of every block (being changed, 2026-11-18): main,
# preferences, downloadmanager and the downloads' new files (filefetch,
# curlcerts, treepath, folderpicker), linkname, ytdlpattempts, imagefetch,
# reducemanager, the userscript's server (scriptbridge, bridgeserver), the
# fixed lists' sort and the database (playersession, playlistmodel,
# playlistsearch, snapshotqueue, entryorder, mediadb), and ytdlp, whose
# helpers (context, translate) clash with those of openwith, fileactions and
# linkresolver, thumbservice and framegrabber (the notification's
# picture and the thumbnails past 1080p, 2026-11-18), and openwith (the
# system's App info opening the settings), scenepreview and previewrub (the
# rub's edges and the place it keeps, 2026-11-18). The blocks of
# 2026-11-18 (the user's request: what the Termux build compiled alone and
# hadn't changed for two days) keep apart the files whose
# anonymous-namespace names clash: seekpreview and
# scenepreview (kWidth, kHeight), historylist and onlinelist (savedOf,
# entryOf), openwith and fileactions (context, cursor).
mediaplayer_unity_blocks(MediaPlayerApp
    BLOCK:system
        src/clipboard.cpp src/haptics.cpp src/keyboard.cpp
        src/notifications.cpp src/systemgestures.cpp src/memorycare.cpp
        src/medianotification.cpp
    BLOCK:base
        src/documents.cpp src/justify.cpp src/naturalorder.cpp
        src/timetext.cpp src/viewtops.cpp src/mediakind.cpp
        src/statefile.cpp
    BLOCK:media
        src/thumbnailer.cpp
        src/foldermedia.cpp src/mediaindex.cpp
    BLOCK:lists
        src/filebrowser.cpp src/homestream.cpp src/masonrylayout.cpp
    BLOCK:preview_a
        src/seekpreview.cpp src/framehint.cpp
        src/screenrate.cpp src/framepacing.cpp src/mediainfo.cpp
    BLOCK:preview_b
        src/imageinfo.cpp
    BLOCK:lists_a
        src/medialist.cpp src/playqueue.cpp src/historylist.cpp
        src/devicelist.cpp src/medialists.cpp src/mediaentry.cpp
    BLOCK:lists_b
        src/onlinelist.cpp src/seedlists.cpp src/linkkinds.cpp
        src/playlistlibrary.cpp src/positionbook.cpp
    BLOCK:library
        src/m3ufile.cpp src/tilelayout.cpp src/homefeed.cpp
        src/fileactions.cpp
    BLOCK:links
        src/linkresolver.cpp src/appaccess.cpp
)

# The video reducer's engine (src/reduce/; probe.cpp is vreduce_plan's alone).
if(TARGET vreduce_core)
    mediaplayer_unity_blocks(vreduce_core
        BLOCK:reduce_io
            src/reduce/audio.cpp src/reduce/av.cpp src/reduce/decode.cpp
            src/reduce/encode_mediacodec.cpp src/reduce/input.cpp
        BLOCK:reduce_flow
            src/reduce/mux.cpp src/reduce/pipeline.cpp src/reduce/policy.cpp
            src/reduce/progress.cpp src/reduce/scale.cpp
    )
endif()

# The QML. Out of every block: what changes now (Main, PlaylistInfo,
# SettingsPanel, DownloadsView, DownloadFolders, ScriptBridgeSettings,
# SceneThumbnail: the frames on screen raised, SearchBox: its magnifier an
# icon, HomeScreen and HomePlaylists: the fixed lists, MediaLine: the rub's
# area, 2026-11-18),
# VectorPicture (built only with SVG support) and the modules' loaders.
# qml_views_c and _d (2026-11-18, the user's request) hold what the Termux
# build compiled alone and hadn't changed for two days. qmlcachegen puts
# each file in a namespace of its own, so QML files never clash in a block.
mediaplayer_qml_sources(player_blocks MediaPlayer
    BLOCK:qml_home_a
        HomeForYou HomeRow HomeGrid HomeListBar HomeMasonry HomeMasonryTile
        HomeMediaView
    BLOCK:qml_home_b
        HomeFolders HomeRail HomeSortMenu HomeTile HomeViewMenu HomeLine
        HomeBrowseRow HomeTileMenu
    BLOCK:qml_surfaces
        RailSwipe HomeTools IdleHide AppearanceSettings EasedShade
        BarShadow GlassSurface GroundLight ScrollTop
    BLOCK:qml_dialogs
        AppDialog DialogButton OutlinedField ConfirmDialog Toast
        ErrorPopup UrlPopup
    BLOCK:qml_settings
        SettingsToggle SettingsChoice SettingsInfo MetadataInfo
        PlayerMenuBar ReducePrompt
    BLOCK:qml_widgets
        Icon HeaderButton ViewButton EqualizerBars ExtBadge FolderRow
        SectionLabel NewBadge CircleButton
    BLOCK:qml_views_a
        Images SmoothMenu EdgeDrag
    BLOCK:qml_views_b
        SlidingPanel TileView PinchZoom ReductionsView ComicView
    BLOCK:qml_views_c
        VideoGestures ItemActions MediaTile
    BLOCK:qml_views_d
        RenameDialog StatusNotice PlaylistsDialog PlaylistTabs
        FileBrowserPanel
)
mediaplayer_unity_blocks(MediaPlayer ${player_blocks})
mediaplayer_qml_sources(controls_blocks MediaControls
    BLOCK:qml_controls_a
        AudioControl ControlImages PlaybackSeekControl PlaybackRateControl
    BLOCK:qml_controls_b
        PlaybackControl CustomSlider CustomButton BarButton
)
mediaplayer_unity_blocks(MediaControls ${controls_blocks})
