# The app's interface alone, for a page in the browser (web/README.md; the
# user, 2026-12-24: "fazer só a casca do app, só a interface sem função, para
# ficar mais fácil visualizar o resultado da interface antes de ter que
# compilar o app inteiro"). Qt for WebAssembly, by emcc; a project of its own,
# as tests/ is. The QML isn't here: the page brings it (web/ts).
cmake_minimum_required(VERSION 3.28)
project(owlview_shell LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT EMSCRIPTEN)
    message(FATAL_ERROR "web/ is for Qt for WebAssembly: web/build.py")
endif()

get_filename_component(root "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
include(${root}/cmake/appversion.cmake)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Svg
    QuickVectorImage ShaderTools)
qt_standard_project_setup(REQUIRES 6.8)

# owl-stl, at the app's commit (cmake/owl.cmake): its parts without threads.
set(OWL_STL_DIR "" CACHE PATH "owl-stl's source at the app's commit (build.py)")
if(NOT EXISTS ${OWL_STL_DIR}/include/owl/async/worker.h)
    message(FATAL_ERROR "OWL_STL_DIR: no owl-stl in \"${OWL_STL_DIR}\"")
endif()

# The app's folders: its includes are flat.
file(GLOB_RECURSE app_headers CONFIGURE_DEPENDS ${root}/src/*.h)
set(app_folders ${app_headers})
list(TRANSFORM app_folders REPLACE "/[^/]+$" "")
list(REMOVE_DUPLICATES app_folders)

# Compiled as they are, by their header's name: what draws and lays out. A
# type not here gets a double.
set(real
    animations colors draw drawtext drawwindows icons lamp render
    backstack clipboard credits emojinames headerrow hittest info inforows keyboard
    masonrylayout tabs tilelayout timetext viewmodes
    fileicons foldericons homeitems mediakind preferences previewrub selection
    videoaspect)
# What those lean on.
set(helpers
    applocale applog appversion cubeworld environment framepacing justify
    localaddress logfile screenlock settingswriter tileviewmodes)
# The app's header, with a body of the page's (src/webgpu/): the phone's GPU is
# asked in OpenGL ES 3.2, the browser's in WebGPU.
set(drawn_by_dawn cubeview)

set(app_sources)
foreach(name IN LISTS real helpers drawn_by_dawn)
    set(found ${app_headers})
    list(FILTER found INCLUDE REGEX "/${name}\\.h$")
    if(NOT found)
        message(FATAL_ERROR "the app has no ${name}.h any more: web/CMakeLists.txt")
    endif()
    list(APPEND app_sources ${found})
    string(REGEX REPLACE "\\.h$" ".cpp" source "${found}")
    if(EXISTS ${source} AND NOT name IN_LIST drawn_by_dawn)
        list(APPEND app_sources ${source})
    endif()
endforeach()

# The doubles of the rest, from the app's headers.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(doubles ${CMAKE_CURRENT_BINARY_DIR}/doubles)
get_target_property(moc Qt6::moc LOCATION)
set(moc_includes)
foreach(module IN ITEMS Core Gui Qml Quick QmlIntegration)
    list(APPEND moc_includes
        -I ${QT6_INSTALL_PREFIX}/include -I ${QT6_INSTALL_PREFIX}/include/Qt${module})
endforeach()
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_doubles.py
        --moc ${moc} --src ${root}/src --out ${doubles}
        ${moc_includes} --real ${real} ${drawn_by_dawn}
    COMMAND_ERROR_IS_FATAL ANY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${app_headers} ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_doubles.py)

qt_add_executable(owlview)
qt_add_qml_module(owlview
    URI "io.qt.filenameprovider"
    RESOURCE_PREFIX "/shell"
    NO_CACHEGEN
    QML_FILES src/imports.qml
    SOURCES
        ${app_sources}
        ${doubles}/doubles.h ${doubles}/doubles.cpp
)
target_sources(owlview PRIVATE
    src/main.cpp
    src/bytes.h
    src/bases.h src/bases.cpp
    src/double.h src/double.cpp
    src/pictures.h src/pictures.cpp
    src/texts.h src/texts.cpp
    src/onethread/worker.cpp
    src/onethread/logthread.cpp
    src/webgpu/cubepicture.h src/webgpu/cubepicture.cpp
    src/webgpu/cubeview.cpp
    ${OWL_STL_DIR}/src/async/registry.cpp
    ${OWL_STL_DIR}/src/async/mutex.cpp
    ${OWL_STL_DIR}/src/log/logger.cpp
    ${OWL_STL_DIR}/src/external/qt/async/thread.cpp
    ${OWL_STL_DIR}/src/external/qt/core/naturalorder.cpp
    ${OWL_STL_DIR}/src/external/qt/log/bridge.cpp
    ${OWL_STL_DIR}/src/external/qt/log/logger.cpp
    ${OWL_STL_DIR}/src/external/qt/log/ring.cpp
)

# Qt Multimedia's three types (mediaplayer.h).
qt_add_library(multimedia STATIC)
qt_add_qml_module(multimedia
    URI "QtMultimedia"
    VERSION 6.0
    OUTPUT_DIRECTORY QtMultimedia
    SOURCES src/mediaplayer.h src/mediaplayer.cpp
)

foreach(target IN ITEMS owlview multimedia)
    target_include_directories(${target} PRIVATE
        src src/webgpu ${doubles} ${app_folders} ${CMAKE_CURRENT_BINARY_DIR}
        ${OWL_STL_DIR}/include)
endforeach()
target_link_libraries(multimedia PRIVATE Qt6::Quick)
target_link_libraries(owlview PRIVATE
    Qt6::Quick Qt6::QuickControls2 Qt6::Svg Qt6::QuickVectorImage
    multimedia multimediaplugin embind)

target_precompile_headers(owlview PRIVATE $<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src/pch.h>)

# The glass's shaders, compiled by qsb: the page can't.
qt_add_shaders(owlview "glass_shaders"
    PREFIX "/qt/qml/Ui"
    BASE ${root}/qml/ui
    FILES
        ${root}/qml/ui/look/shaders/glassblurh.frag
        ${root}/qml/ui/look/shaders/glassblurv.frag
)

# Dawn's WebGPU for C++, by Emscripten's own port of it: it downloads the
# release its version pins, and compiles it once.
target_compile_options(owlview PRIVATE --use-port=emdawnwebgpu)
target_link_options(owlview PRIVATE
    --use-port=emdawnwebgpu
    -sALLOW_MEMORY_GROWTH=1
    -sSTACK_SIZE=5MB
    # No code made from text: a host that forbids it still runs the page.
    -sDYNAMIC_EXECUTION=0)
