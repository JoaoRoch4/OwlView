# The app's source folders (the user's decision of 2026-12-01: src/ had
# grown too big). Each file lives in the folder of its role, and every folder
# that holds sources is an include directory, by its whole path: the
# #include "x.h" lines stay flat, as they were, the same way as the
# my_imgui_sdl3_vulkan project's target_include_directories. A flat include
# finds the first x.h along these folders, so no two headers may share a
# name: owl_source_dirs() refuses the configure when two do, and when a
# folder under src/ holds headers without being listed here.
#
# owl_source_dirs(<out var> <src dir>): the list, for the app (CMakeLists.txt)
# and the tests (tests/CMakeLists.txt), which pass their own path to src/.
function(owl_source_dirs out src)
    cmake_path(ABSOLUTE_PATH src NORMALIZE OUTPUT_VARIABLE src)
    string(REGEX REPLACE "/$" "" src "${src}")
    set(dirs
        ${src}                          # main.cpp
        ${src}/core                     # the app's own utilities, settings, log, version
        ${src}/media/playback           # what plays: the session, aspect, frame pacing, info
        ${src}/media/formats            # the image format plugins, what a file is
        ${src}/media/thumbs             # thumbnails, previews, frames of a video
        ${src}/library                  # what the user keeps: lists, playlists, history, the database, Home
        ${src}/storage                  # the file system: browser, actions, folders, Android's trees
        ${src}/jobs                     # long work in the background: downloads, conversions
        ${src}/connection/net           # the web: yt-dlp, gallery-dl, libcurl, links
        ${src}/connection/bridge        # the app's local server: the script's bridge, the debug bridge
        ${src}/presentation/style       # how things look: Draw and its kinds, colours, light, motion
        ${src}/presentation/ui          # the screen's state: tabs, Back, layouts, panels' info
        ${src}/android                  # Android alone: JNI, notifications, gestures, permissions
    )

    # Every folder with headers is listed (src/reduce and src/ts are their
    # own: the reducer's .hpp files, the TypeScript protocol).
    file(GLOB_RECURSE headers LIST_DIRECTORIES false "${src}/*.h")
    set(seen)
    set(duplicates)
    foreach(header IN LISTS headers)
        cmake_path(GET header PARENT_PATH folder)
        string(FIND "${folder}/" "${src}/reduce/" in_reduce)
        string(FIND "${folder}/" "${src}/ts/" in_ts)
        if(in_reduce EQUAL 0 OR in_ts EQUAL 0)
            continue()
        endif()
        list(FIND dirs "${folder}" listed)
        if(listed EQUAL -1)
            message(FATAL_ERROR "${header}: its folder is not in "
                "cmake/sourcedirs.cmake (a new folder of src/ goes there)")
        endif()
        cmake_path(GET header FILENAME name)
        list(FIND seen "${name}" at)
        if(at GREATER -1)
            list(APPEND duplicates "${name}")
        endif()
        list(APPEND seen "${name}")
    endforeach()
    if(duplicates)
        list(REMOVE_DUPLICATES duplicates)
        set(where)
        foreach(name IN LISTS duplicates)
            foreach(header IN LISTS headers)
                cmake_path(GET header FILENAME other)
                if(other STREQUAL name)
                    string(APPEND where "\n  ${header}")
                endif()
            endforeach()
        endforeach()
        message(FATAL_ERROR "Two headers of src/ share a name, which the "
            "flat #include can't tell apart:${where}")
    endif()

    set(${out} ${dirs} PARENT_SCOPE)
endfunction()
