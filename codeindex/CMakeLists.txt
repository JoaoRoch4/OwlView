# SPDX-License-Identifier: BSD-3-Clause
#
# codeindex: reads the app's C++ (src/) through Clang's LibTooling into a
# database that agents query instead of grepping, and that writes the factual
# parts of docs/. A CMake project of its own, built and tested in the cloud
# (preset ci, .github/workflows/codeindex.yml: clang 23 from apt.llvm.org) and
# natively on Termux (preset termux, the LLVM 23 of ~/llvm-23); the app's build
# never sees it.
cmake_minimum_required(VERSION 3.28)
project(codeindex VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ClangConfig.cmake accepts only its exact version (23.1.x), so the major is
# checked here instead of in find_package.
find_package(Clang CONFIG REQUIRED)
if(NOT LLVM_VERSION_MAJOR EQUAL 23)
  message(FATAL_ERROR "codeindex needs Clang 23, found ${LLVM_PACKAGE_VERSION} "
                      "(${Clang_DIR}); set Clang_DIR to LLVM 23's lib/cmake/clang")
endif()
find_package(reflectcpp CONFIG REQUIRED)
find_package(sqlgen CONFIG REQUIRED)
find_package(CLI11 CONFIG REQUIRED)
find_package(xxHash CONFIG REQUIRED)
find_package(Catch2 3 CONFIG REQUIRED)
find_package(Threads REQUIRED)

separate_arguments(CODEINDEX_LLVM_DEFINITIONS NATIVE_COMMAND "${LLVM_DEFINITIONS}")

# Everything but main.cpp, linked by the program and by the tests.
add_library(codeindex_core STATIC
  src/compiledb.cpp
  src/hashing.cpp
  src/indexer.cpp
  src/managedthread.cpp
  src/memorybudget.cpp
  src/memorymanagement.cpp
  src/metatypes.cpp
  src/parser.cpp
  src/signature.cpp
  src/sqlitestore.cpp
  src/version.cpp
)
# parser.cpp derives from Clang's classes: an LLVM built without RTTI has no
# typeinfo for them (~/llvm-23 and apt.llvm.org's both have it).
if(NOT LLVM_ENABLE_RTTI)
  set_source_files_properties(src/parser.cpp PROPERTIES COMPILE_OPTIONS -fno-rtti)
endif()
target_include_directories(codeindex_core PUBLIC src)
# ~/llvm-23 was packaged for $PREFIX: its LLVM_INCLUDE_DIRS and
# CLANG_INCLUDE_DIRS name $PREFIX/include, which holds LLVM 21's headers (and
# CMake drops it as an implicit directory). The libraries are found relative to
# the package, so the headers are taken from beside them too.
target_include_directories(codeindex_core SYSTEM PUBLIC
  "${LLVM_INSTALL_PREFIX}/include")
target_compile_definitions(codeindex_core PUBLIC
  ${CODEINDEX_LLVM_DEFINITIONS}
  CODEINDEX_VERSION="${PROJECT_VERSION}"
  CODEINDEX_RESOURCE_DIR="${LLVM_LIBRARY_DIR}/clang/${LLVM_VERSION_MAJOR}")
# The shared libraries only (clang-cpp and LLVM), never the static components.
target_link_libraries(codeindex_core PUBLIC
  clang-cpp LLVM reflectcpp::reflectcpp sqlgen::sqlgen xxHash::xxhash
  Threads::Threads)

# What only Termux needs (the termux preset sets it).
option(CODEINDEX_TERMUX "Building natively on Termux, with ~/llvm-23" OFF)

# Termux's clang driver puts -rpath=$PREFIX/lib ahead of every flag of ours,
# and $PREFIX/lib has LLVM 21's libLLVM.so and libclang-cpp.so under the same
# unversioned names: a program linked as it comes loads them and fails
# (cannot locate llvm::DisableABIBreakingChecks). As ~/llvm-23's own
# extract.sh does for its binaries, each program gets its RUNPATH rewritten
# after the link with LLVM 23's lib/ first.
# Elsewhere the libraries' versioned names keep them apart: nothing to do.
if(CODEINDEX_TERMUX)
  find_program(CODEINDEX_PATCHELF patchelf REQUIRED)
  set(CODEINDEX_RUNPATH "${LLVM_LIBRARY_DIR}:/data/data/com.termux/files/usr/lib")
endif()
function(codeindex_llvm_first target)
  if(CODEINDEX_TERMUX)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND "${CODEINDEX_PATCHELF}" --set-rpath "${CODEINDEX_RUNPATH}"
              "$<TARGET_FILE:${target}>"
      VERBATIM)
  endif()
endfunction()

add_executable(codeindex src/main.cpp)
target_link_libraries(codeindex PRIVATE codeindex_core CLI11::CLI11)
codeindex_llvm_first(codeindex)

enable_testing()
add_executable(codeindex_tests
  tests/test_compiledb.cpp
  tests/test_metatypes.cpp
  tests/test_parser.cpp
  tests/test_smoke.cpp
  tests/test_sqlitestore.cpp
  tests/test_threads.cpp
)
target_compile_definitions(codeindex_tests PRIVATE
  CODEINDEX_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")

target_link_libraries(codeindex_tests PRIVATE codeindex_core Catch2::Catch2WithMain)
# Catch2 built for Termux's Android writes to logcat (__android_log_write), and
# its CMake package doesn't link liblog; Termux has no stub, the system has it.
if(CODEINDEX_TERMUX)
  find_library(CODEINDEX_ANDROID_LOG log PATHS /system/lib64 NO_DEFAULT_PATH
               REQUIRED)
  target_link_libraries(codeindex_tests PRIVATE ${CODEINDEX_ANDROID_LOG})
endif()
codeindex_llvm_first(codeindex_tests)

# Prints one real unit's adjusted command, to check by hand that it parses.
add_executable(codeindex_print_args tests/print_args.cpp)
target_link_libraries(codeindex_print_args PRIVATE codeindex_core)
codeindex_llvm_first(codeindex_print_args)
include(Catch)
# Each Catch2 tag ([store], [threads]...) is a ctest label: ctest -L store.
catch_discover_tests(codeindex_tests DISCOVERY_MODE PRE_TEST ADD_TAGS_AS_LABELS)

# `codeindex index` over a mini project (tests/test_index.py), run by uv on its
# own Python 3.15 (`uv run --script`). Not on Termux: uv has no Python 3.15
# for Android, and the phone's system Python stays out of it.
find_program(CODEINDEX_UV uv)
if(CODEINDEX_UV AND NOT CODEINDEX_TERMUX)
  add_test(NAME index
           COMMAND "${CODEINDEX_UV}" run --script
                   "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_index.py" -v)
  set_tests_properties(index PROPERTIES
    LABELS index
    TIMEOUT 1200
    ENVIRONMENT "CODEINDEX_BIN=$<TARGET_FILE:codeindex>;CODEINDEX_CXX=${CMAKE_CXX_COMPILER}")
endif()
