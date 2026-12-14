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
    REF 8b7e6f6332e9f3a956dffa77e96b47b565169317
    SHA512 82dde9e15f3c065700038ef1a5ccfcabc2e49a61179c8fc2e5892408b4a9fdc49325173fd14de0afe20ef0a34ae38180160ebf9ae45831ee243762df8a227329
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
