# The app's addresses (the user's request of 2026-12-03: "remova
# completamente todos os endereços hardcoded por macros"): src/core/addresses.h
# holds them all as macros, which the C++ includes. This reads that same
# header, so that what CMake hands on comes from it too:
# - every one-line definition, `#define OWL_<NAME> "text"` or
#   `#define OWL_<NAME> 123`, becomes a CMake variable of the same name, and
#   OWL_ADDRESS_NAMES lists them (one made of other macros is the C++'s alone);
# - CMakeLists.txt takes the Kotlin classes' package from OWL_JAVA_PACKAGE
#   (QT_ANDROID_PACKAGE_NAME), and on Android writes every OWL_ value into
#   qtmediaplayer.properties, which android/build.gradle.kts makes
#   BuildConfig fields (the Kotlin's) and manifest placeholders of, and whose
#   OWL_APP_ID is its applicationId.
# It also checks what no macro reaches: the Kotlin sources are in the
# package's folder, and android/res/xml/shortcuts.xml (a resource, which no
# placeholder reaches) names the share classes and categories of the header.
# A change to either file configures again.
set(_owl_root "${CMAKE_CURRENT_LIST_DIR}/..")
set(_owl_header "${_owl_root}/src/core/addresses.h")
set(_owl_shortcuts "${_owl_root}/android/res/xml/shortcuts.xml")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_owl_header}" "${_owl_shortcuts}")

file(READ "${_owl_header}" _owl_text)
# A definition clang-format broke after its name is one line again.
string(REGEX REPLACE "\\\\\n[ \t]*" "" _owl_text "${_owl_text}")
string(REGEX MATCHALL "#define OWL_[A-Z0-9_]+ [^\n]*" _owl_lines "${_owl_text}")
set(OWL_ADDRESS_NAMES)
# One MATCHES per if(): CMake evaluates every MATCHES of a condition before
# its OR, and the one that fails clears the other's CMAKE_MATCH_<n>.
foreach(_owl_line IN LISTS _owl_lines)
    if(_owl_line MATCHES "^#define (OWL_[A-Z0-9_]+) \"([^\"\\\\]*)\"$")
        set(${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
        list(APPEND OWL_ADDRESS_NAMES ${CMAKE_MATCH_1})
    elseif(_owl_line MATCHES "^#define (OWL_[A-Z0-9_]+) ([0-9]+)$")
        set(${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
        list(APPEND OWL_ADDRESS_NAMES ${CMAKE_MATCH_1})
    endif()
endforeach()

foreach(_owl_name IN ITEMS OWL_APP_ID OWL_JAVA_PACKAGE OWL_JNI_PACKAGE
        OWL_CATEGORY_SHARE_PLAY OWL_CATEGORY_SHARE_DOWNLOAD)
    if(NOT DEFINED ${_owl_name})
        message(FATAL_ERROR "src/core/addresses.h: no one-line ${_owl_name}")
    endif()
endforeach()
string(REPLACE "." "/" _owl_slashed "${OWL_JAVA_PACKAGE}")
if(NOT _owl_slashed STREQUAL OWL_JNI_PACKAGE)
    message(FATAL_ERROR "src/core/addresses.h: OWL_JNI_PACKAGE "
        "(${OWL_JNI_PACKAGE}) is not OWL_JAVA_PACKAGE (${OWL_JAVA_PACKAGE}) "
        "with slashes")
endif()
if(NOT IS_DIRECTORY "${_owl_root}/android/src/${OWL_JNI_PACKAGE}")
    message(FATAL_ERROR "src/core/addresses.h: the Kotlin classes are not in "
        "android/src/${OWL_JNI_PACKAGE} (OWL_JAVA_PACKAGE is their package)")
endif()
file(READ "${_owl_shortcuts}" _owl_text)
foreach(_owl_value IN ITEMS "${OWL_JAVA_PACKAGE}.SharePlay"
        "${OWL_JAVA_PACKAGE}.ShareDownload" "${OWL_CATEGORY_SHARE_PLAY}"
        "${OWL_CATEGORY_SHARE_DOWNLOAD}")
    string(FIND "${_owl_text}" "\"${_owl_value}\"" _owl_at)
    if(_owl_at EQUAL -1)
        message(FATAL_ERROR "android/res/xml/shortcuts.xml doesn't name "
            "${_owl_value} (src/core/addresses.h): write it there too")
    endif()
endforeach()
