# A quick compile-and-run check for a cloud session (Claude on the web), with
# the desktop Qt and the system's SQLite instead of vcpkg. It finds compile
# errors before the Tests workflow does; it never replaces it.
#
#   git clone --depth 1 https://github.com/getml/reflect-cpp /tmp/rfl-src
#   git clone --depth 1 https://github.com/JoaoRoch4/owl-stl /tmp/owl-stl
#   cmake -S tests/quick -B /tmp/quick -G Ninja -DCMAKE_CXX_COMPILER=clang++-23 \
#     -DCMAKE_C_COMPILER=clang-23 -DCMAKE_PREFIX_PATH=/opt/Qt/6.12.1/gcc_64 \
#     -DRFL_DIR=/tmp/rfl-src -DOWL_STL_DIR=/tmp/owl-stl
#   cmake --build /tmp/quick && QT_QPA_PLATFORM=offscreen ctest --test-dir /tmp/quick
#
# QUICK_TESTS picks the pure tests that need only the search core and the
# media.db (tst_mediadb too, with the system's SQLite); the `chk` target only compiles the screen tests, which need the
# whole app to run.
cmake_minimum_required(VERSION 3.25)
project(owlview_quick C CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
enable_testing()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Test Concurrent Quick Qml)
find_package(SQLite3 REQUIRED)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(S ${ROOT}/src)
set(T ${ROOT}/tests)
set(QUICK_TESTS "searchquery;searchscore;tagscope;tagsuggestions;mediadb"
    CACHE STRING "Pure tests built against the search core")
set(RFL_DIR "" CACHE PATH "A reflect-cpp checkout, for tst_savedsearches")
# owl-stl's Qt part (owl::qt-core: naturalCompare), from source as in the app.
set(OWL_STL_DIR "" CACHE PATH "An owl-stl checkout, for owl::qt-core")
if(NOT OWL_STL_DIR)
  message(FATAL_ERROR "-DOWL_STL_DIR=<an owl-stl checkout> (see the top)")
endif()
add_subdirectory(${OWL_STL_DIR}/src/external/qt owl-qt)

# The app's includes are flat: every folder of src/ is an include directory.
file(GLOB_RECURSE headers ${S}/*.h)
set(dirs)
foreach(h ${headers})
  get_filename_component(d ${h} DIRECTORY)
  list(APPEND dirs ${d})
endforeach()
list(REMOVE_DUPLICATES dirs)
get_target_property(qt_core_includes Qt6::Core INTERFACE_INCLUDE_DIRECTORIES)
list(GET qt_core_includes 0 qt_include)
get_filename_component(qt_include ${qt_include} DIRECTORY)

set(core
    ${S}/library/search/tagscope.cpp
    ${S}/library/search/searchscore.cpp
    ${S}/library/search/searchquery.cpp
    ${S}/library/search/tagsuggestions.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stub_posttags.cpp
    ${S}/library/database/mediadb.cpp
    ${S}/library/entryorder.cpp
    ${S}/media/formats/mediakind.cpp
    ${S}/library/medialist.cpp)

foreach(t ${QUICK_TESTS})
  add_executable(tst_${t} ${T}/tst_${t}.cpp ${core})
  target_include_directories(tst_${t} PRIVATE ${qt_include}/QtQml ${dirs} ${T})
  target_link_libraries(tst_${t} PRIVATE Qt6::Core Qt6::Gui Qt6::Test
                                         Qt6::Concurrent SQLite::SQLite3 owl::qt-core)
  add_test(NAME ${t} COMMAND tst_${t})
endforeach()

# The screen tests of the search, compiled only.
add_library(chk OBJECT
    ${T}/tst_ui_homesearch.cpp ${T}/tst_ui_playlistsearch.cpp
    ${T}/tst_playlistsearch.cpp ${T}/tst_filebrowser.cpp ${T}/tst_homefeed.cpp
    ${S}/library/playlist/playlistsearch.cpp ${S}/storage/filebrowser.cpp
    ${S}/library/search/searchservice.cpp ${S}/library/home/homefeed.cpp
    ${S}/core/settingswriter.cpp)
target_include_directories(chk PRIVATE ${T}/ui ${T}/stubs ${qt_include}/QtQuickTest
                                       ${qt_include}/QtQml ${qt_include}/QtQuick ${dirs} ${T})
target_link_libraries(chk PRIVATE Qt6::Core Qt6::Gui Qt6::Test Qt6::Concurrent Qt6::Quick Qt6::Qml
                          owl::qt-core)

# SavedSearches reads and writes through the StateFile, which needs the real
# reflect-cpp (the app's comes from vcpkg).
if(RFL_DIR)
  add_library(rfl STATIC ${RFL_DIR}/src/reflectcpp.cpp ${RFL_DIR}/src/reflectcpp_json.cpp
                         ${RFL_DIR}/src/yyjson.c)
  target_include_directories(rfl PUBLIC ${RFL_DIR}/include ${RFL_DIR}/include/rfl/thirdparty)
  add_executable(tst_savedsearches ${T}/tst_savedsearches.cpp ${S}/library/search/savedsearches.cpp
                                   ${S}/library/search/searchquery.cpp ${S}/core/statefile.cpp)
  target_include_directories(tst_savedsearches PRIVATE ${qt_include}/QtQml ${dirs} ${T})
  target_link_libraries(tst_savedsearches PRIVATE Qt6::Core Qt6::Gui Qt6::Test Qt6::Concurrent rfl)
  add_test(NAME savedsearches COMMAND tst_savedsearches)
endif()
