# owl-stl (JoaoRoch4/owl-stl), the ::stl package, from its own repository
# since 2026-12-12 (the user: "o pacote também é aqui agora"). A new commit
# there reaches the app only through a new REF and SHA512 here, and the
# same version in vcpkg.json: the stl's CLAUDE.md says how.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO JoaoRoch4/owl-stl
    REF daf38842000c48979170082d0a26e28881a8c286
    SHA512 d036247b3913a887b9c161d5d27d6c96e133a42862e17427b521dbb5ee48d0b57e090611f8583ee6d8ff43d743279118926e2d680b8ed968061d9d933ab4252d
    HEAD_REF main
)

vcpkg_check_features(OUT_FEATURE_OPTIONS FEATURE_OPTIONS
    FEATURES
        fileinfo OWL_STL_FILEINFO
)

# owl-stl::fileinfo finds FFmpeg through pkg-config, with all three readers
# on, as the OwlView needs them (its cmake/owlstl.cmake checks).
set(options "")
if("fileinfo" IN_LIST FEATURES)
    vcpkg_find_acquire_program(PKGCONFIG)
    list(APPEND options
        "-DPKG_CONFIG_EXECUTABLE=${PKGCONFIG}"
        -DOWL_STL_FFMPEG=ON
        -DOWL_STL_TAGLIB=ON
        -DOWL_STL_EXIV2=ON)
endif()

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        ${FEATURE_OPTIONS}
        ${options}
        -DOWL_STL_FILEINFO_TOOLS=OFF
    MAYBE_UNUSED_VARIABLES
        OWL_STL_FILEINFO_TOOLS
        OWL_STL_FFMPEG
        OWL_STL_TAGLIB
        OWL_STL_EXIV2
        PKG_CONFIG_EXECUTABLE
)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME owl-stl CONFIG_PATH share/owl-stl)

file(REMOVE_RECURSE
    "${CURRENT_PACKAGES_DIR}/debug/include"
    "${CURRENT_PACKAGES_DIR}/debug/share")
if(NOT "fileinfo" IN_LIST FEATURES)
    # Headers only: nothing for a debug build.
    file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug")
endif()

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
