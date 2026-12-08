# owl-stl: the ::stl namespace, headers only (the user, 2026-12-07: "faz
# dentro do repo do owl mesmo como um pacote"). HDelegate (a call kept without
# the heap), HTalk (signals and slots on it) and HJni (Java and Kotlin from
# C++, on <jni.h> alone). Nothing of Qt's: maestro-build, which has no Qt,
# uses it too.
#
# The OwlView takes it from the tree (add_subdirectory, in the app and in
# tests/); maestro-build through vcpkg, with the overlay port in its ports/
# that downloads a commit of this repository and installs this folder
# (find_package(owl-stl CONFIG REQUIRED), target owl-stl::owl-stl). The
# version is the package's, apart from the app's VERSION: raise it when a
# header changes, so vcpkg's binary cache knows the new one.
cmake_minimum_required(VERSION 3.21)
project(owl-stl VERSION 0.1.0 LANGUAGES CXX)

add_library(owl-stl INTERFACE)
add_library(owl-stl::owl-stl ALIAS owl-stl)
target_compile_features(owl-stl INTERFACE cxx_std_23)
target_include_directories(owl-stl INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)

# Installed only as a project of its own (vcpkg): inside the OwlView's build
# it is a part of the tree.
if(PROJECT_IS_TOP_LEVEL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)
    install(TARGETS owl-stl EXPORT owl-stl-targets)
    install(DIRECTORY include/stl TYPE INCLUDE)
    install(EXPORT owl-stl-targets
        NAMESPACE owl-stl::
        DESTINATION ${CMAKE_INSTALL_DATADIR}/owl-stl)
    configure_package_config_file(cmake/owl-stl-config.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/owl-stl-config.cmake
        INSTALL_DESTINATION ${CMAKE_INSTALL_DATADIR}/owl-stl)
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/owl-stl-config-version.cmake
        COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/owl-stl-config.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/owl-stl-config-version.cmake
        DESTINATION ${CMAKE_INSTALL_DATADIR}/owl-stl)
endif()
