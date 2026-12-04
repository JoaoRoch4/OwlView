# Unity blocks for the whole build, and the QML modules' precompiled header
# (the user's request of 2026-11-20: "organiza a build inteira em pch e
# unity", with "quanto maior o arquivo menor o bloco"). Included at the end of
# CMakeLists.txt, once every target exists.
#
# A block compiles its sources as one file (CMake's UNITY_BUILD_MODE GROUP):
# their headers are parsed once, on top of the target's PCH. On the phone that
# beats compiling the files one by one, even when an edit recompiles its whole
# block (the user, 2026-11-20). Every source of src/ and every QML file's C++
# is in a block; nothing is listed by hand. cmake/unity_blocks.py packs each
# target's sources at configure time, in path order, into blocks of at most a
# budget of bytes and a number of members, so big files share a block with
# few others and one at or past the budget compiles alone. It reads each C++
# source's file-local names (anonymous namespaces, statics, macros) and never
# puts two that share one in a block. <build>/unity-blocks.txt lists the
# blocks and the names that kept files apart.
#
# The blocks are packed again at each configure only (not at each edit), so a
# file that grows keeps its block until then; below, what keeps them between
# configures and merges the fast ones. A member is not in CMake's
# compile_commands.json, which lists the block's unity_*.cxx instead:
# <build>/clangd/ (below) has every member under its block's command, for
# clangd and for the checks (buildApk.py -C, the tidy and ast targets).
#
# -DMEDIAPLAYER_UNITY=OFF builds every source alone again.

option(MEDIAPLAYER_UNITY "Compile the sources in unity blocks" ON)
# A block's size: its sources' bytes (for a QML file's C++, the .qml's), and
# its members. qmlcachegen's ahead-of-time C++ is about ten times the .qml
# (Main.qml, 52 KB, became 600 KB), so with MEDIAPLAYER_QML_AOT its blocks
# are smaller; bytecode only, a QML file's C++ is mostly a byte array.
set(MEDIAPLAYER_UNITY_CPP_BYTES 32768 CACHE STRING
    "Most bytes of C++ source in a unity block")
set(MEDIAPLAYER_UNITY_CPP_MEMBERS 8 CACHE STRING
    "Most C++ sources in a unity block")
if(MEDIAPLAYER_QML_AOT)
    set(qml_bytes 24576)
    set(qml_members 8)
else()
    set(qml_bytes 65536)
    set(qml_members 16)
endif()
set(MEDIAPLAYER_UNITY_QML_BYTES ${qml_bytes} CACHE STRING
    "Most bytes of .qml in a unity block")
set(MEDIAPLAYER_UNITY_QML_MEMBERS ${qml_members} CACHE STRING
    "Most QML files in a unity block")

# Every QML file's C++ includes these (70 of 70 in build-max, 2026-11-16), and
# nothing else of note: parsed once per module instead of once per block. The
# app's own PCH (CMakeLists.txt) can't be shared: another target, other flags.
# Config has a single QML file, and the image plugins and vreduce_plan a
# single source each: a PCH only pays where two or more files parse it.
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
    # The presets build only the apk target, which ALL doesn't reach: made
    # before the app's sources, it is there for the checks after any build.
    add_dependencies(MediaPlayerApp clangd_database)
    foreach(checks tidy ast)
        if(TARGET ${checks})
            add_dependencies(${checks} clangd_database)
        endif()
    endforeach()
endif()

if(NOT MEDIAPLAYER_UNITY)
    return()
endif()
if(NOT Python3_FOUND)
    message(WARNING "No Python: no unity blocks (cmake/unity_blocks.py packs "
        "them), every source compiles alone")
    return()
endif()

# One line per source for cmake/unity_blocks.py: target, kind, the source and
# the file whose size weighs it. The C++ of src/ (not the generated sources:
# moc's, the type registrations, the plugins' init, rcc's); the QML files'
# qmlcachegen C++, <module>_<file>_qml.cpp, weighed by the .qml.
set(listing "budget cpp ${MEDIAPLAYER_UNITY_CPP_BYTES} ${MEDIAPLAYER_UNITY_CPP_MEMBERS}\n")
string(APPEND listing "budget qml ${MEDIAPLAYER_UNITY_QML_BYTES} ${MEDIAPLAYER_UNITY_QML_MEMBERS}\n")
set(unity_targets "")
foreach(target MediaPlayerApp vreduce_core MediaPlayer MediaControls)
    if(NOT TARGET ${target})
        continue()
    endif()
    get_target_property(sources ${target} SOURCES)
    get_target_property(source_dir ${target} SOURCE_DIR)
    set(count 0)
    foreach(source IN LISTS sources)
        if(source MATCHES "^\\$<")
            continue()
        endif()
        cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${source_dir}"
            NORMALIZE OUTPUT_VARIABLE path)
        if(path MATCHES "/\\.rcc/qmlcache/${target}_(.+)_qml\\.cpp$")
            string(APPEND listing
                "${target}\tqml\t${path}\t${source_dir}/${CMAKE_MATCH_1}.qml\n")
            math(EXPR count "${count} + 1")
        elseif(path STREQUAL "${CMAKE_SOURCE_DIR}/src/main.cpp")
            # main.cpp compiles alone: the one file in the global namespace,
            # it reaches the app's names through src/core/owl.h, whose
            # using-declarations and aliases in owl:: no other file should
            # see by sharing a block with it (src/CLAUDE.md).
            continue()
        elseif(path MATCHES "^${CMAKE_SOURCE_DIR}/src/.+\\.cpp$")
            string(APPEND listing "${target}\tcpp\t${path}\t${path}\n")
            math(EXPR count "${count} + 1")
        endif()
    endforeach()
    if(count GREATER 1)
        list(APPEND unity_targets ${target})
    endif()
endforeach()

# The blocks stay as they were (the user, 2026-11-23: "carregar todos os
# arquivos dos blocos antigos"): <build>/unitybuild/blocks.tsv keeps the
# build dir's blocks with the seconds each took, and a clean build (-c, which
# keeps unitybuild/) packs the same blocks, so ccache finds them. Packing by
# path order alone moved every block after a new file (backstack.cpp, 11-23:
# the -x build that followed missed ccache in nearly every block); now a new
# file starts a block of its own, and a gone one leaves its block. Fast
# blocks merge whole ("faz os blocos unity que compilam rápido se unirem"):
# after each build of the app, the packer reads ninja's log for the blocks'
# times and, when blocks would merge, writes unity/replan, on which the
# configure depends, so the next build configures again and merges them, as
# long as their summed times stay within MEDIAPLAYER_UNITY_SECONDS (0: the
# slowest block's). The cloud keeps unitybuild/ in a cache of its own
# (builddir-*), and merges at its next run's configure.
set(MEDIAPLAYER_UNITY_SECONDS 0 CACHE STRING
    "Most seconds of compile a merged unity block may sum (0: the slowest block's)")
set(unity_dir ${CMAKE_BINARY_DIR}/unity)
set(unity_state ${CMAKE_BINARY_DIR}/unitybuild/blocks.tsv)
set(unity_replan ${unity_dir}/replan)
file(WRITE ${unity_dir}/sources.txt "${listing}")
set(unity_command ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/cmake/unity_blocks.py
    ${unity_dir}/sources.txt ${unity_dir}/blocks.cmake
    ${CMAKE_BINARY_DIR}/unity-blocks.txt
    --state ${unity_state} --build ${CMAKE_BINARY_DIR}
    --seconds ${MEDIAPLAYER_UNITY_SECONDS})
execute_process(COMMAND ${unity_command} RESULT_VARIABLE packed)
if(NOT packed EQUAL 0)
    message(FATAL_ERROR "cmake/unity_blocks.py failed (${packed})")
endif()
if(NOT EXISTS ${unity_replan})
    file(WRITE ${unity_replan} "")
endif()
# Packed again when the packer or this file changes, or when a build's times
# merge blocks (unity/replan); not at each edit.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/cmake/unity_blocks.py ${unity_replan})
# The cloud (MEDIAPLAYER_UNITY_REPLAN OFF in the -ci presets) keeps the
# times in the state for its next run, whose fresh runner configures anyway,
# but never configures again in this one: the stamp it writes is one CMake
# doesn't depend on. With it, the qmllint step after the build re-ran CMake,
# vcpkg and the merged blocks (2026-11-23).
option(MEDIAPLAYER_UNITY_REPLAN
    "Configure again after a build whose times would merge unity blocks" ON)
if(MEDIAPLAYER_UNITY_REPLAN)
    set(unity_stamp ${unity_replan})
else()
    set(unity_stamp ${unity_dir}/replan-next-run)
endif()
if(TARGET MediaPlayerApp)
    add_custom_command(TARGET MediaPlayerApp POST_BUILD
        COMMAND ${unity_command} --replan ${unity_stamp}
        VERBATIM)
endif()
foreach(target IN LISTS unity_targets)
    set_target_properties(${target} PROPERTIES
        UNITY_BUILD ON
        UNITY_BUILD_MODE GROUP)
endforeach()
include(${unity_dir}/blocks.cmake)
