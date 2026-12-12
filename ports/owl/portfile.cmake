# owl (JoaoRoch4/owl-stl), the owl package, from its own repository since
# 2026-12-12 (the user: "o pacote também é aqui agora"): here for owl::owl
# (HDelegate, HTalk), owl::fileinfo, the one info window's reader, and
# owl::serial, the app's files in MessagePack. A new
# commit there reaches the app only through a new REF and SHA512 here, and
# the same version in vcpkg.json: owl-stl's CLAUDE.md says how. The
# maestro-build has the same port (its ports/owl, with the feature term).
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO JoaoRoch4/owl-stl
    REF ff5d0e9808183166c98b9d4ce985a743390958b8
    SHA512 70ecf85f8ba5b41e44aa31a58e2f4cbd5fd43af48852f0a291bbada36b4c9f91709990dbfbd24625d38fe957afac015626ad42b82fa1b7ddd204eb7281a13a56
    HEAD_REF main
)

vcpkg_check_features(OUT_FEATURE_OPTIONS FEATURE_OPTIONS
    FEATURES
        fileinfo OWL_FILEINFO
        term OWL_TERM
        serial OWL_SERIAL
)

# owl::fileinfo finds FFmpeg through pkg-config, with all three readers on.
set(options "")
if("fileinfo" IN_LIST FEATURES)
    vcpkg_find_acquire_program(PKGCONFIG)
    list(APPEND options
        "-DPKG_CONFIG_EXECUTABLE=${PKGCONFIG}"
        -DOWL_FFMPEG=ON
        -DOWL_TAGLIB=ON
        -DOWL_EXIV2=ON)
endif()

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        ${FEATURE_OPTIONS}
        ${options}
        -DOWL_FILEINFO_TOOLS=OFF
    MAYBE_UNUSED_VARIABLES
        OWL_FILEINFO_TOOLS
        OWL_FFMPEG
        OWL_TAGLIB
        OWL_EXIV2
        OWL_TERM
        OWL_SERIAL
        PKG_CONFIG_EXECUTABLE
)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME owl CONFIG_PATH share/owl)

file(REMOVE_RECURSE
    "${CURRENT_PACKAGES_DIR}/debug/include"
    "${CURRENT_PACKAGES_DIR}/debug/share")
if(NOT "fileinfo" IN_LIST FEATURES)
    # Headers only: nothing for a debug build.
    file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug")
endif()

# The license, and NOTICE's credits to termcolor and FTXUI (the user,
# 2026-12-12: "deixa os créditos").
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE" "${SOURCE_PATH}/NOTICE")
