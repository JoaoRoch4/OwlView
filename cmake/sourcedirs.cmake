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
        ${src}/core/applog              # the app's log: owl-stl's Qt log, its file and ring
        ${src}/core/commands            # the app's commands: the log window's box and the agents' server
        ${src}/core/profiler            # the debuggable apps' own profiler: call stacks and the flame graph
        ${src}/media/playback           # what plays: the session, aspect, frame pacing, info
        ${src}/media/formats            # the image format plugins, what a file is
        ${src}/media/stats              # the statistics over the video: its frames, the GPU's time, the graph
        ${src}/media/thumbs             # thumbnails, previews, frames of a video
        ${src}/media/info               # what a file holds: the probers and the one info window
        ${src}/media/images             # pictures on screen: the animated one (owl::image)
        ${src}/library                  # what the user keeps: the lists, the history, the online list
        ${src}/library/database         # a medium: the entry, the database, the phone's index
        ${src}/library/playlist         # the playlists, the queue that plays, .m3u8
        ${src}/library/post             # image boards' posts and their tags
        ${src}/library/home             # the Home's lists and the positions it resumes
        ${src}/library/search           # the search by title and tags: the query, the points
        ${src}/storage                  # the file system: browser, actions, folders, Android's trees
        ${src}/jobs                     # long work in the background: downloads, conversions
        ${src}/connection/web           # the web: yt-dlp, libcurl fetches, certificates
        ${src}/connection/link          # links: kinds, names, the prompt, the resolver
        ${src}/connection/gallery       # gallery-dl and the boards' logins
        ${src}/connection/bridge        # the app's local server: the script's bridge, the debug bridge
        ${src}/presentation/logwindow   # the log windows: their list (LogModel)
        ${src}/presentation/style       # how things look: Draw and its kinds, colours, light, motion
        ${src}/presentation/demo        # the OpenGL ES demo: the cube and its confetti
        ${src}/presentation/sounds      # libsounds.a: the app's sounds, decoded by libopus
        ${src}/presentation/ui          # the screen's state: tabs, Back, layouts, panels' info
        ${src}/android                  # Android alone: the JNI calls
        ${src}/android/app              # the app on Android: accesses, language, Open with
        ${src}/android/screen           # screen and touch: frame hints, immersive, gestures
        ${src}/android/notify           # Android's notifications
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
