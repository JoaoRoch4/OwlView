# The app's version (the user's request of 2026-11-28: "inicia um controle de
# versão do 0.0.90 ... a cada modificação sobe"): VERSION at the repository's
# root, one "major.minor.patch[-suffix]" line, its patch raised with every
# change that reaches the app. Included by the app's CMakeLists.txt and the
# tests' one: sets MEDIAPLAYER_VERSION (the whole line, suffix included: the
# APK's versionName) and MEDIAPLAYER_VERSION_CODE (Android's versionCode,
# major × 1000000 + minor × 1000 + patch, so it always grows;
# src/core/appversion.cpp's code() says the same), and writes
# appversion_value.h into the current binary dir for src/core/appversion.cpp
# alone: a new version
# recompiles that one file, not the whole app as a -D on the target would.
set(_mediaplayer_root "${CMAKE_CURRENT_LIST_DIR}/..")
file(STRINGS "${_mediaplayer_root}/VERSION" MEDIAPLAYER_VERSION LIMIT_COUNT 1)
string(STRIP "${MEDIAPLAYER_VERSION}" MEDIAPLAYER_VERSION)
# A pre-release suffix after a dash (0.1.0-beta, the user, 2026-12-12: "o
# owlview agora é 0.1.0b") goes into the version's name only: versionCode is
# the numbers', as src/core/appversion.cpp's code() reads them.
if(NOT MEDIAPLAYER_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)(-[0-9A-Za-z.]+)?$")
    message(FATAL_ERROR "VERSION: \"${MEDIAPLAYER_VERSION}\" is not major.minor.patch[-suffix]")
endif()
set(_major ${CMAKE_MATCH_1})
set(_minor ${CMAKE_MATCH_2})
set(_patch ${CMAKE_MATCH_3})
if(_minor GREATER 999 OR _patch GREATER 999)
    message(FATAL_ERROR "VERSION: minor and patch go up to 999 (versionCode)")
endif()
math(EXPR MEDIAPLAYER_VERSION_CODE "${_major} * 1000000 + ${_minor} * 1000 + ${_patch}")
# A new VERSION configures again.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_mediaplayer_root}/VERSION")
# Rewritten only when the version changed.
configure_file("${CMAKE_CURRENT_LIST_DIR}/appversion_value.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/appversion_value.h" @ONLY)
message(STATUS "OwlView ${MEDIAPLAYER_VERSION} (versionCode ${MEDIAPLAYER_VERSION_CODE})")
