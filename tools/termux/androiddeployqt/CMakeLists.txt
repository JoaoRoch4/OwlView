# androiddeployqt for Termux: Termux's Qt has no androiddeployqt, so it is
# built from qtbase's own source (src/tools/androiddeployqt, public Qt Core
# API only) at the tag of Termux's Qt, which must also be the version of the
# Qt for Android in ~/Qt. Built and installed by tools/termux/setup-termux.py:
#   cmake -S tools/termux/androiddeployqt -B <build> -G Ninja -DQTBASE_DIR=<qtbase at v<version>>
#   cmake --build <build> && cmake --install <build> --prefix $PREFIX
# installs $PREFIX/lib/qt6/bin/androiddeployqt, beside Termux's other Qt tools.
cmake_minimum_required(VERSION 3.28)
project(androiddeployqt LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(QTBASE_DIR "" CACHE PATH "qtbase's source at the tag of the host Qt")
set(tool "${QTBASE_DIR}/src/tools/androiddeployqt")
if(NOT EXISTS "${tool}/main.cpp")
  message(FATAL_ERROR "QTBASE_DIR (${QTBASE_DIR}) has no src/tools/androiddeployqt/main.cpp")
endif()

find_package(Qt6 REQUIRED COMPONENTS Core)
# The source and the host Qt must be the same release: androiddeployqt reads
# the deployment settings Qt's CMake of that release writes.
file(STRINGS "${QTBASE_DIR}/.cmake.conf" qtbase_version REGEX "^set\\(QT_REPO_MODULE_VERSION")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" qtbase_version "${qtbase_version}")
if(NOT qtbase_version STREQUAL Qt6Core_VERSION)
  message(FATAL_ERROR "qtbase is ${qtbase_version}, the host Qt ${Qt6Core_VERSION}")
endif()

add_executable(androiddeployqt "${tool}/main.cpp")
target_include_directories(androiddeployqt PRIVATE "${QTBASE_DIR}/src/tools/shared")
# The defines qtbase's own CMakeLists.txt gives the tool.
target_compile_definitions(androiddeployqt PRIVATE
    QT_NO_CAST_FROM_ASCII QT_NO_CAST_TO_ASCII QT_NO_QPAIR QT_NO_URL_CAST_FROM_STRING)
target_link_libraries(androiddeployqt PRIVATE Qt6::Core)
set_target_properties(androiddeployqt PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
install(TARGETS androiddeployqt RUNTIME DESTINATION lib/qt6/bin)
