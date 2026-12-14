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
    REF 398b1f464195d6fe1c311671a7a648668b2b9e68
    SHA512 bc1f4e1d70b573a6063832fb695fe6adce28cebc2ef35da599ad57c167943587e9d80512e1c87dcb82ede66111d31d923a292f795b0791471b652b41e870b2c7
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
