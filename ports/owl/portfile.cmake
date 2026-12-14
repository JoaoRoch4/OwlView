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
    REF c0181d5a6e2e9668a5528dff867f4476c071ee3e
    SHA512 78ba1e9b130d44048975e8122ccc5c2c208ba60baf9df0e06b8bd4b62da865e2b17eca1b65b650dbccb4e88ed0ce1b457a3a27248c9db91c27acc3facd3d2552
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
if(NOT "fileinfo" IN_LIST FEATURES AND NOT "serial" IN_LIST FEATURES)
    # Headers only: nothing for a debug build (fileinfo and serial's
    # libowl.a are libraries).
    file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug")
endif()

# The license, and NOTICE's credits to termcolor and FTXUI (the user,
# 2026-12-12: "deixa os créditos").
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE" "${SOURCE_PATH}/NOTICE")
