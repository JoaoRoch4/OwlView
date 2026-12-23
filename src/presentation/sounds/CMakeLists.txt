# SPDX-License-Identifier: BSD-3-Clause
# libsounds.a (the user, 2026-12-23: "cria a libsounds.a e toca ao avançar na
# navegação"): the app's own sounds, kept as Opus files inside the library
# and decoded by vcpkg's libopus ("Usa o libopus no vcpkg"). Its own folder
# and CMakeLists.txt: the app and tests/ both add it. A folder here for each
# situation (README.md); a .mp3 or .wav put in one is made a .opus by `maestro
# B` (`maestro sounds`), and every .opus goes in ("quando for compilar, ele
# junta tudo no ponto A e depois no executável").
find_package(Qt6 REQUIRED COMPONENTS Core Multimedia)
find_package(Opus CONFIG REQUIRED)

# CONFIGURE_DEPENDS: ninja looks at the folders at each build and runs CMake
# again only when a .opus came or went (the maestro doesn't configure a folder
# that is up to date). The .qrc is written only when its list changed.
file(GLOB sound_files RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/*/*.opus)
# Qt reads the list below without undoing XML's escapes, so a name can't have
# what needs one.
if(sound_files MATCHES "[&<>\"]")
    message(FATAL_ERROR "sounds: rename the .opus (and its original) without "
        "& < > or quotes: ${sound_files}")
endif()
list(TRANSFORM sound_files REPLACE "(.+)"
    "        <file alias=\"\\1\">${CMAKE_CURRENT_SOURCE_DIR}/\\1</file>")
list(JOIN sound_files "\n" sound_files)
file(CONFIGURE OUTPUT sounds.qrc @ONLY CONTENT [[<RCC>
    <qresource prefix="/sounds">
@sound_files@
    </qresource>
</RCC>
]])

# add_library, not qt_add_library: that one adds the ABI to the file's name
# on Android. The .qrc compiled as a source keeps the sounds in the .a
# itself (qt_add_resources on a target leaves them in objects beside it);
# sounds.cpp then calls Q_INIT_RESOURCE, or the linker would drop them.
qt_add_resources(sounds_rcc ${CMAKE_CURRENT_BINARY_DIR}/sounds.qrc)
add_library(sounds STATIC
    loudness.h loudness.cpp
    opusfile.h opusfile.cpp
    sounds.h sounds.cpp
    ${sounds_rcc}
)
target_include_directories(sounds PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core)
target_link_libraries(sounds PUBLIC Qt6::Core PRIVATE Qt6::Multimedia Opus::opus
    owl::owl owl::qt-async)
