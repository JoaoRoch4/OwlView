# The user's own libraries from source, compiled apart from the app: owl-stl's
# owl::qt-core, owl::qt-image, owl::image and owl::texture, and the vkl's vkg
# (owl::gl). The user, 2026-12-22: "a STL e o VKL compilarem por conta própria
# e deixarem uma biblioteca .a". cmake/owl.cmake's owl_import_ownlibs()
# configures and builds this in build/ownlibs/<the app's build dir>/, with the
# app's toolchain and flags, then imports ownlibs.cmake, written here.
cmake_minimum_required(VERSION 3.25)
project(OwnLibs LANGUAGES C CXX)

# As the app's.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(${CMAKE_CURRENT_LIST_DIR}/../owl.cmake)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui)
owl_find_packages()
owl_add_owl_qt()
owl_add_owl_image()
owl_add_owl_texture()

export(TARGETS owl-qt-core owl-qt-image owl-image owl-texture owl-gl vkg
    NAMESPACE ownlibs:: FILE ${CMAKE_BINARY_DIR}/ownlibs.cmake)
add_custom_target(ownlibs
    DEPENDS owl-qt-core owl-qt-image owl-image owl-texture vkg)
