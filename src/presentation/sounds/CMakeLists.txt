# SPDX-License-Identifier: BSD-3-Clause
# libsounds.a (the user, 2026-12-23: "cria a libsounds.a e toca ao avançar na
# navegação"): the app's own sounds, kept as Opus files inside the library
# and decoded by vcpkg's libopus ("Usa o libopus no vcpkg"). Its own folder
# and CMakeLists.txt: the app and tests/ both add it. A new sound is a file
# in sounds.qrc, its address in src/core/addresses.h and a line of kSounds
# (sounds.cpp).
find_package(Qt6 REQUIRED COMPONENTS Core Multimedia)
find_package(Opus CONFIG REQUIRED)

# add_library, not qt_add_library: that one adds the ABI to the file's name
# on Android. The .qrc compiled as a source keeps the sounds in the .a
# itself (qt_add_resources on a target leaves them in objects beside it);
# sounds.cpp then calls Q_INIT_RESOURCE, or the linker would drop them.
qt_add_resources(sounds_rcc sounds.qrc)
add_library(sounds STATIC
    loudness.h loudness.cpp
    opusfile.h opusfile.cpp
    sounds.h sounds.cpp
    ${sounds_rcc}
)
target_include_directories(sounds PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core)
target_link_libraries(sounds PUBLIC Qt6::Core PRIVATE Qt6::Multimedia Opus::opus)
