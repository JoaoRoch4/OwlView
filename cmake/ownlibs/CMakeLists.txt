# The user's own libraries from source, compiled apart from the app: owl-stl
# (all the app links of it) and the vkl's vkg (owl::gl) and glesk
# (owl::glesk). The user, 2026-12-22: "a STL e o VKL compilarem por conta própria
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
owl_add_source()

set(libraries owl owl-fileinfo owl-serial owl-qt-core owl-qt-image owl-qt-log
    owl-qt-async owl-qt-agent
    owl-image owl-texture vkg glesk)
# owl-glesk is exported as ownlibs::glesk, the name the vkl's own target would
# take too: two of one name stop the app's configure.
set_target_properties(glesk PROPERTIES EXPORT_NAME vkl-glesk)
export(TARGETS ${libraries} owl-gl owl-glesk
    NAMESPACE ownlibs:: FILE ${CMAKE_BINARY_DIR}/ownlibs.cmake)
add_custom_target(ownlibs DEPENDS ${libraries})
