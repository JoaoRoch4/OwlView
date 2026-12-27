# The app's own profiler (src/core/profiler; the user, 2026-12-27: "Coloca
# também um profiler dentro dos apps de debug"): in the debuggable builds,
# which keep the frame pointers and the functions' names it reads, and out of
# the release's, whose symbols are stripped. The app's CMakeLists.txt and the
# tests' one include this; profiler_build.h, in the current binary dir, tells
# src/core/profiler which one it is (a -D on the target would compile the whole
# app again).
set(_profiler_default OFF)
if(CMAKE_BUILD_TYPE STREQUAL "Debug" OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
    set(_profiler_default ON)
endif()
option(MEDIAPLAYER_PROFILER "The app can profile itself (src/core/profiler)" ${_profiler_default})
if(MEDIAPLAYER_PROFILER)
    set(MEDIAPLAYER_PROFILER_VALUE true)
else()
    set(MEDIAPLAYER_PROFILER_VALUE false)
endif()
configure_file("${CMAKE_CURRENT_LIST_DIR}/profiler_build.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/profiler_build.h" @ONLY)
