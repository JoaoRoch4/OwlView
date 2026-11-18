cmake_minimum_required(VERSION 3.28)
project(build_interactive VERSION 0.1.0 LANGUAGES CXX)

# QtMediaPlayer's buildApk.py in C++, with a menu for the arrow keys and
# touch (docs/superpowers/specs/2026-11-17-buildinteractive-design.md).
# Built twice from the same sources: in native Termux (preset termux, build/,
# the one clangd reads), the binary that builds, and in the Fedora container
# (preset fedora, build-fedora/), which shows the menu and hands the run to
# the native one through `native`.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra -Wpedantic)

find_package(doctest CONFIG REQUIRED)

# The parts without a terminal or a phone, which the unit tests link.
add_library(build_interactive_core STATIC
  src/options.cpp
  src/target.cpp
)
target_include_directories(build_interactive_core PUBLIC src)

add_executable(buildInteractive src/main.cpp)
target_link_libraries(buildInteractive PRIVATE build_interactive_core)

enable_testing()
file(GLOB UNIT_TEST_SOURCES CONFIGURE_DEPENDS tests/unit/*.cpp)
add_executable(unit_tests ${UNIT_TEST_SOURCES})
target_link_libraries(unit_tests PRIVATE build_interactive_core
                                         doctest::doctest)
add_test(NAME unit COMMAND unit_tests)

# The option table against buildapk/cli.py's parser: an option added there
# fails here until the table has it too.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_test(NAME cli_drift
    COMMAND Python3::Interpreter
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_drift.py
            $<TARGET_FILE:buildInteractive>
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/..)
endif()
